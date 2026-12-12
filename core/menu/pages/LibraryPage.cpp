#include "menu/pages/LibraryPage.h"
#include "menu/pages/GameControlsPage.h"
#include "menu/pages/TextInputPage.h"
#include "emu/Emulator.h"
#include "io/Platform.h"
#include "io/Settings.h"
#include "menu/AppMenu.h"
#include "menu/ThumbnailLibrary.h"
#include "menu/pages/AppMenuLayout.h"
#include "menu/pages/LibraryGrid.h"

#include <algorithm>

namespace
{
    // The list/cards switch, top right, the sort chip left of it, and the
    // filter (all games / only those with a color pack) left of that.
    constexpr float kChipW = 36.0f, kChipH = 13.0f;
    constexpr float kChipX = kContentRight - kChipW;
    constexpr float kChipY = kPageTitleY + (kPageTitleHeight - kChipH) / 2.0f;
    constexpr float kSortW = 50.0f; // Room for the "Unreleased" sort label
    constexpr float kSortX = kChipX - 4.0f - kSortW;
    constexpr float kFilterW = 40.0f;
    constexpr float kFilterX = kSortX - 4.0f - kFilterW;
    // On headsets with passthrough: AR (the room around the screen) on/off,
    // left of the filter.
    constexpr float kArW = 32.0f;
    constexpr float kArX = kFilterX - 4.0f - kArW;
    constexpr const char *kArLabel = "AR";
    constexpr const char *kFilterAll = "All";
    constexpr const char *kNoPacks = "None of these games has a color pack";
    constexpr const char *kLookingForPacks = "Looking for color packs\xE2\x80\xA6";
    constexpr const char *kSortAz = "A\xE2\x80\x93Z";
    constexpr const char *kSortRecent = "Recent";
    using SortMode = ThumbnailLibrary::SortMode;
    constexpr SortMode kSortModes[] = {SortMode::Az, SortMode::Official, SortMode::Unreleased, SortMode::Homebrew, SortMode::Score};
    constexpr const char *kSortNames[] = {kSortAz, "Official", "Unreleased", "Homebrew", "High to low score"};
    constexpr int kSortCount = 5;
    constexpr int kPickerCount = kSortCount + 2;
    constexpr float kSearchW = 16.0f;
    constexpr const char *kSearchLabel = "Search games...";
    constexpr const char *kClearSearch = "Clear search";
    constexpr float kPopupX = kContentX + 119.0f, kPopupW = 96.0f, kPopupRow = 15.0f;
    constexpr float kPopupBottom = kContentBottom - 2.0f;
    constexpr float kPopupY = kPopupBottom - kPopupRow * kPickerCount - 8.0f;
    constexpr const char *kMakingText = " \xC2\xB7 making thumbnails\xE2\x80\xA6";
    constexpr const char *kDownloadingText = " \xC2\xB7 loading covers\xE2\x80\xA6";

    XrColor4f WithAlpha(XrColor4f c, float alpha)
    {
        c.a *= alpha;
        return c;
    }
} // namespace

void LibraryPage::Init(UiRenderer &ui, const UiMenuResources &resources)
{
    m_library = resources.thumbnails;
    m_emulator = resources.emulator;
    m_appMenu = resources.appMenu;
    m_settings = resources.settings;
    m_platform = resources.platform;
    ui.EnsureGlyphsForText(resources.cardFont, kMakingText);
    ui.EnsureGlyphsForText(resources.cardFont, kDownloadingText);
    if (m_recentView)
        ui.EnsureGlyphsForText(resources.bodyFont, "No recently played games yet");

    if (HasGames())
    {
        m_grid = std::make_shared<LibraryGrid>(ui, resources, *m_library, kContentX, kContentTop, kContentWidth,
                                               kContentHeight);
        m_grid->SetListView(m_settings && m_settings->libraryListView);
        m_grid->onPlay = [this](int game) { Play(game); };
        m_grid->onOptions = [this](int game)
        {
            if (!gameControlsPage || !m_library)
                return;
            const auto games = m_library->Games();
            if (game < 0 || game >= static_cast<int>(games.size()))
                return;
            // The next Library OnShow comes from Game details, not a new
            // visit from gameplay. The grid already retains ROM selection
            // and its scroll offset.
            m_returningFromGameDetails = true;
            m_grid->SetSelectedGame(game, false); // explicitly anchor the edited ROM
            // The same details page is used by both Library and Recently
            // played; Back must return to whichever page opened it.
            gameControlsPage->libraryPage = this;
            gameControlsPage->sidebarItem = sidebarItem;
            gameControlsPage->Open(games[game].rom.name, games[game].title);
            Navigate(gameControlsPage, 1);
        };
        m_menu.MenuItems.push_back(m_grid);
        // GPA's real Virtual Boy right trigger = R shoulder, left = L.
        // Keep gameplay bindings untouched; these are Library-only actions.
        m_menu.RPress = [this]() { if (!m_settings || m_settings->virtualBoyControllerMode) ToggleView(); };
        m_menu.LPress = [this]() { if (!m_settings || m_settings->virtualBoyControllerMode) ToggleSort(); };
        // Restore the upstream Y/X shortcuts immediately in vanilla mode.
        m_menu.YPress = [this]() { if (m_settings && !m_settings->virtualBoyControllerMode) ToggleView(); };
        m_menu.XPress = [this]() { if (m_settings && !m_settings->virtualBoyControllerMode) ToggleSort(); };
        ui.EnsureGlyphsForText(resources.cardFont,
                              std::string(kSortAz) + kSortRecent + "OfficialUnreleasedHomebrewScore" + kFilterAll + kArLabel);
        ui.EnsureGlyphsForText(resources.cardBoldFont, std::string(kSortAz) + "OfficialUnreleasedHomebrewHigh to low score");
        ui.EnsureGlyphsForText(resources.bodyFont, std::string(kNoPacks) + kLookingForPacks + "No matching games");
        for (auto font : {resources.cardFont,resources.cardBoldFont})
            ui.EnsureGlyphsForText(font, std::string(kSearchLabel)+kClearSearch);
    }
    else
    {
        m_emptyList = MakeList(ui, resources);
        Platform *platform = m_platform;
        if (!platform->HasRomsFolder())
        {
            // Only reachable if "Change ROMs folder" (Settings) cleared the
            // folder this session - picking again needs an app restart.
            m_emptyList->AddHeader("No ROMs folder");
            m_pickEntry = m_emptyList->AddEntry("Pick ROMs folder", [this, platform](MenuItem *)
                                                {
                                                    platform->RequestChangeRomsFolder();
                                                    m_pickEntry->SetText("Folder cleared - restart the app!");
                                                },
                                                nullptr, nullptr, UiIconId::RomList);
        }
        else
        {
            m_emptyList->AddHeader("No games yet");
            const bool desktop = resources.buttonMappingProfile == ButtonMappingProfile::Desktop;
            m_emptyList->AddEntry(desktop ? "Put .vb ROMs in the roms folder next to VBoy Color" : "Put .vb ROMs in your ROMs folder",
                                  nullptr, nullptr, nullptr, UiIconId::VbCartridge);
            m_emptyList->AddEntry(desktop ? "...or drop one on this window" : "...then restart the app", nullptr, nullptr,
                                  nullptr, UiIconId::None)
                ->reserveIconSpace = true;
        }
        m_menu.MenuItems.push_back(m_emptyList);
    }
    m_menu.Init();
}

bool LibraryPage::HasGames() const { return m_library && m_library->AllCount() > 0; }

std::string LibraryPage::Subtitle() const
{
    if (m_recentView || !HasGames())
        return "";
    const size_t count = m_library->Games().size(), all = m_library->AllCount();
    if (!m_library->Search().empty()) return std::to_string(count)+" found";
    // VR's extra AR chip leaves less room for status text.
    if (ShowsArChip()) return std::to_string(count);
    std::string text = m_library->IsOnlyPacks() ? std::to_string(count) + " of " + std::to_string(all) + " games"
                                                       : std::to_string(all) + (all == 1 ? " game" : " games");
    // Keep the header clear of the search and filter chips. The grid
    // continues displaying its existing loading placeholders.
    return text;
}

std::vector<MenuHint> LibraryPage::Hints() const
{
    const char *back = m_emulator && m_emulator->HasGame() ? "Resume" : "Back";
    if (!m_grid)
        return {{UiIconId::ButtonA, "Select"}, {UiIconId::ButtonB, back}};
    const bool vbMode = !m_settings || m_settings->virtualBoyControllerMode;
    if (m_sortOpen)
        return {{UiIconId::ButtonA, "Select"}, {UiIconId::ButtonB, "Cancel"},
                {vbMode ? UiIconId::MapTriggerLeft : UiIconId::ButtonX, "Sort"}};
    if (m_recentView)
        return {{UiIconId::ButtonA, "Play"},
                {UiIconId::ButtonB, back},
                {vbMode ? UiIconId::MapTriggerRight : UiIconId::ButtonY, m_grid->IsListView() ? "Card view" : "List view"},
                {UiIconId::MapSelect, "Edit", vbMode ? "SEL" : "L3"}};

    const char *viewAction = m_grid->IsListView() ? "Card view" : "List view";
    return {{UiIconId::ButtonA, "Play"},
            {UiIconId::ButtonB, back},
            {vbMode ? UiIconId::MapTriggerRight : UiIconId::ButtonY, viewAction},
            {vbMode ? UiIconId::MapTriggerLeft : UiIconId::ButtonX, "Sort"},
            {UiIconId::MapSelect, "Edit", vbMode ? "SEL" : "L3"}};
}

void LibraryPage::InvalidateGridLabels()
{
    if (m_grid) m_grid->InvalidateLabels();
}

void LibraryPage::SetFocused(bool focused)
{
    if (!focused)
    {
        m_vbSelectPending = false;
        DismissOverlay();
    }
    MenuPage::SetFocused(focused);
}

bool LibraryPage::DismissOverlay()
{
    if (!m_sortOpen) return false;
    m_sortOpen = false;
    return true;
}

void LibraryPage::OnShow()
{
    m_vbSelectPending = false;
    DismissOverlay();
    m_sortPointerConsumed = false;
    if (m_library)
        m_library->SetRecentView(m_recentView);
    if (m_grid)
    {
        // Library and Recently played share the user's card/list preference,
        // but each keeps its own selected ROM and scroll position.
        if (m_settings)
            m_grid->SetListView(m_settings->libraryListView);
        m_grid->RefreshLabels();
    } // Preserve ROM selection even if scores changed sort order.

    // On normal Library entry, highlight the currently running game. On
    // return from Game details, preserve the previous selection and scroll:
    // otherwise the running game can force a jump to the bottom of the list.
    const bool fromDetails = m_returningFromGameDetails;
    m_returningFromGameDetails = false;
    if (!fromDetails && m_grid && m_emulator && m_library)
    {
        const int index = m_library->IndexOf(m_emulator->RomName());
        if (index >= 0)
            m_grid->SetSelectedGame(index, true);
    }
}

void LibraryPage::Update(uint32_t *buttonState, uint32_t *lastButtonState, float deltaSeconds)
{
    using namespace ButtonMapper;
    auto fresh = [&](int device, int button) {
        return (buttonState[device] & ButtonMapping[button]) && !(lastButtonState[device] & ButtonMapping[button]);
    };
    auto any = [&](int button) { return fresh(DeviceGamepad, button) || fresh(DeviceLeftTouch, button) || fresh(DeviceRightTouch, button); };
    const bool vb = !m_settings || m_settings->virtualBoyControllerMode;
    const bool sortPressed = vb ? fresh(DeviceGamepad, EmuButton_LShoulder) : any(EmuButton_X);
    if (m_sortPointerConsumed)
    {
        m_sortPointerConsumed = false;
        m_vbSelectPending = false;
        return;
    }
    if (!m_sortOpen && !m_recentView && m_grid && sortPressed)
    {
        m_vbSelectPending = false;
        ToggleSort();
        return; // no simultaneous grid input on the opening frame
    }
    if (m_sortOpen)
    {
        m_vbSelectPending = false;
        if (any(EmuButton_B) || sortPressed)
            DismissOverlay();
        else if (any(EmuButton_A))
            ApplySort(m_sortCursor);
        else if (any(EmuButton_Up) || fresh(DeviceGamepad, EmuButton_LeftStickUp))
            m_sortCursor = (m_sortCursor + kPickerCount - 1) % kPickerCount;
        else if (any(EmuButton_Down) || fresh(DeviceGamepad, EmuButton_LeftStickDown))
            m_sortCursor = (m_sortCursor + 1) % kPickerCount;
        if (m_grid) m_grid->RefreshLabels();
        return;
    }
    if (m_grid) m_grid->RefreshLabels(); // async metadata/filter sorting may have changed indices
    MenuPage::Update(buttonState, lastButtonState, deltaSeconds);
    if (m_sortOpen || !m_grid || !m_grid->Selected || !m_grid->onOptions)
    {
        m_vbSelectPending = false;
        return;
    }
    const bool vbMode = vb;
    const bool selectDown = (buttonState[DeviceGamepad] & ButtonMapping[EmuButton_Back]) != 0;
    const bool selectWasDown = (lastButtonState[DeviceGamepad] & ButtonMapping[EmuButton_Back]) != 0;
    const bool startDown = (buttonState[DeviceGamepad] & ButtonMapping[EmuButton_Enter]) != 0;
    const bool startWasDown = (lastButtonState[DeviceGamepad] & ButtonMapping[EmuButton_Enter]) != 0;
    bool vbSelect = false;
    // Start at any point cancels the pending Edit. The platforms mask
    // both current and previous chord bits, so a masked chord cannot
    // masquerade as a real Select-only release.
    if (!vbMode || startDown || startWasDown)
        m_vbSelectPending = false;
    else if (selectDown && !selectWasDown)
        m_vbSelectPending = true;
    else if (!selectDown)
    {
        vbSelect = m_vbSelectPending && selectWasDown;
        m_vbSelectPending = false;
    }
    // In standard mode L3 means the left thumbstick click, on Quest or
    // a normal XInput pad. In VB mode its real Select button is labeled SEL.
    // The existing long Quest stick-click menu shortcut stays unchanged.
    const bool questStick = (buttonState[DeviceLeftTouch] & ButtonMapping[EmuButton_LThumb]) &&
                            !(lastButtonState[DeviceLeftTouch] & ButtonMapping[EmuButton_LThumb]);
    const bool gamepadStick = !vbMode &&
                              (buttonState[DeviceGamepad] & ButtonMapping[EmuButton_LThumb]) &&
                              !(lastButtonState[DeviceGamepad] & ButtonMapping[EmuButton_LThumb]);
    if (vbSelect || questStick || gamepadStick)
        EditSelected();
}

void LibraryPage::EditSelected()
{
    if (m_grid && m_grid->onOptions && m_grid->SelectedGame() >= 0 &&
        m_grid->SelectedGame() < static_cast<int>(m_library->Games().size()))
        m_grid->onOptions(m_grid->SelectedGame());
}

void LibraryPage::PressExtra() { if (!m_sortOpen) EditSelected(); }

void LibraryPage::Play(int game)
{
    if (!m_library || game < 0 || game >= static_cast<int>(m_library->Games().size()) || !m_emulator)
        return;
    const RomEntry rom = m_library->Games()[game].rom;
    if (m_emulator->LoadRom(rom.fullPath, rom.name))
    {
        if (m_settings)
            m_settings->ApplyGameColors(*m_platform, m_emulator->RomName(), m_emulator->RomCrc()); // this game's colors
        if (m_appMenu)
            m_appMenu->Hide(); // straight to the game
    }
}

void LibraryPage::ToggleView()
{
    if (m_sortOpen || !m_grid)
        return;
    m_grid->SetListView(!m_grid->IsListView());
    if (m_settings)
    {
        m_settings->libraryListView = m_grid->IsListView();
        m_settings->Save(*m_platform);
    }
}

void LibraryPage::ToggleFilter()
{
    if (m_recentView || !m_grid || !m_library)
        return;
    m_library->SetOnlyPacks(!m_library->IsOnlyPacks()); // (the grid keeps its selection if it's still shown)
    m_grid->RefreshLabels();
    if (m_settings)
    {
        m_settings->libraryOnlyPacks = m_library->IsOnlyPacks();
        m_settings->Save(*m_platform);
    }
}

bool LibraryPage::ShowsArChip() const { return !m_recentView && m_grid && m_settings && m_resources && m_resources->passthroughSupported; }

void LibraryPage::ToggleAr()
{
    if (!ShowsArChip())
        return;
    m_settings->passthrough = !m_settings->passthrough;
    m_settings->Save(*m_platform);
}

void LibraryPage::ToggleSort()
{
    if (m_recentView || !m_grid || !m_library)
        return;
    if (DismissOverlay()) return;
    m_sortCursor = 0;
    for (int i = 0; i < kSortCount; ++i)
        if (m_library->GetSortMode() == kSortModes[i]) m_sortCursor = i;
    m_sortOpen = true;
}

void LibraryPage::ApplySort(int index)
{
    DismissOverlay();
    if (index == kSortCount) { OpenSearch(); return; }
    if (index == kSortCount+1) { ApplySearch(""); m_returningFromGameDetails=false; return; }
    if (!m_library || !m_grid || index < 0 || index >= kSortCount ||
        m_library->GetSortMode() == kSortModes[index])
        return;
    m_library->SetSortMode(kSortModes[index]);
    // Explicit user sorting keeps the screen position, not the old ROM.
    m_grid->RefreshLabels(true);
    if (m_settings)
    {
        m_settings->librarySortMode = static_cast<int32_t>(m_library->GetSortMode());
        m_settings->librarySortRecent = false;
        m_settings->Save(*m_platform);
    }
}

void LibraryPage::OpenSearch()
{
    if (m_recentView || !m_library || !searchInputPage) return;
    searchInputPage->back=this;
    searchInputPage->sidebarItem=sidebarItem;
    m_returningFromGameDetails=true; // preserve current selection if the keyboard is canceled
    searchInputPage->Open("Search games",m_library->Search(),false,[this](const std::string &query){ ApplySearch(query); });
    Navigate(searchInputPage,1);
}

void LibraryPage::ApplySearch(const std::string &query)
{
    if (m_recentView || !m_library || !m_grid) return;
    m_library->SetSearch(query);
    m_grid->RefreshLabels(true);
    m_grid->SetSelectedGame(0,true,false);
    // On returning from the keyboard, don't jump to the running game.
    m_returningFromGameDetails=true;
}

void LibraryPage::DrawSortMenu(UiRenderer &ui, float ox, float oy, float alpha)
{
    if (!m_sortOpen || !m_resources || !m_library) return;
    const float x = kPopupX + ox, y = kPopupY + oy;
    ui.DrawQuadRounded(x - 1.0f, y - 1.0f, kPopupW + 2.0f, kPopupBottom - kPopupY + 2.0f,
                       WithAlpha(kMenuLineColor, alpha), 6.0f);
    ui.DrawQuadRounded(x, y, kPopupW, kPopupBottom - kPopupY,
                       WithAlpha(kMenuSidebarColor, alpha), 5.0f);
    for (int i = 0; i < kPickerCount; ++i)
    {
        const float ry = y + 4.0f + i * kPopupRow;
        const bool selected = i == m_sortCursor;
        if (selected)
            ui.DrawQuadRounded(x + 3.0f, ry, kPopupW - 6.0f, kPopupRow,
                               WithAlpha(kMenuSelectionFillColor, alpha), 3.0f);
        const auto font = selected ? m_resources->cardBoldFont : m_resources->cardFont;
        const auto ink = WithAlpha(selected ? kMenuSelectionColor : kMenuTextColor, alpha);
        const float center = ry + kPopupRow / 2.0f;
        const char *label=i<kSortCount ? kSortNames[i] : i==kSortCount ? kSearchLabel : kClearSearch;
        ui.DrawText(font, label, x + 8.0f,
                    center - ui.GetFontPHeight(font) / 2.0f - ui.GetFontPStart(font), 1.0f, ink);
        if (i<kSortCount && kSortModes[i] == m_library->GetSortMode())
            ui.DrawQuadRounded(x + kPopupW - 10.0f, center - 2.0f, 4.0f, 4.0f,
                               WithAlpha(kMenuSelectionColor, alpha), 2.0f);
    }
}

void LibraryPage::Draw(UiRenderer &ui, int transitionDirX, int transitionDirY, float moveProgress, float moveDist,
                       float fadeProgress)
{
    MenuPage::Draw(ui, transitionDirX, transitionDirY, moveProgress, moveDist, fadeProgress);
    if (!m_grid || !m_resources)
        return;
    const float ox = transitionDirX * moveProgress * moveDist, oy = transitionDirY * moveProgress * moveDist;
    const float a = fadeProgress;
    if (!m_recentView)
    {
    // Same search action is accessible from the L/X picker on a physical
    // controller, so the pointer is never required.
    {
        const float x=(ShowsArChip()?kArX:kFilterX)-4.0f-kSearchW+ox, y=kChipY+oy;
        const bool active=m_library && !m_library->Search().empty();
        ui.DrawQuadRounded(x,y,kSearchW,kChipH,WithAlpha(kMenuCardColor,a),kChipH/2);
        constexpr float iconSize = 10.0f;
        if (m_resources->icons)
            m_resources->icons->Draw(ui, kIconSearch, x+(kSearchW-iconSize)/2.0f,
                y+(kChipH-iconSize)/2.0f, iconSize, a, active?kMenuSelectionColor:kMenuDimTextColor);
    }
    // AR: the room around the screen (passthrough) - a headset icon whose
    // lenses light up, and "AR".
    if (ShowsArChip())
    {
        const bool on = m_settings->passthrough;
        const float x = kArX + ox, y = kChipY + oy;
        ui.DrawQuadRounded(x, y, kArW, kChipH, WithAlpha(kMenuCardColor, a), kChipH / 2.0f);
        if (on)
            ui.DrawQuadRounded(x + 1.0f, y + 1.0f, kArW - 2.0f, kChipH - 2.0f, WithAlpha({1.0f, 0.79f, 0.34f, 0.2f}, a),
                               (kChipH - 2.0f) / 2.0f);
        const XrColor4f ink = WithAlpha(on ? kMenuSelectionColor : kMenuDimTextColor, a);
        constexpr float kBodyW = 11.0f, kBodyH = 6.4f;
        const float bx = x + 5.0f, by = y + (kChipH - kBodyH) / 2.0f;
        ui.DrawQuadRounded(bx - 1.6f, by + 2.0f, kBodyW + 3.2f, 1.3f, ink, 0.65f); // (the strap)
        ui.DrawQuadRounded(bx, by, kBodyW, kBodyH, ink, 2.4f);
        // Lenses: the room's colors when it shows, dark when it doesn't.
        const XrColor4f lensOn[2] = {{0.42f, 0.86f, 0.95f, 1.0f}, {0.55f, 0.95f, 0.7f, 1.0f}};
        for (int i = 0; i < 2; ++i)
            ui.DrawQuadRounded(bx + 1.1f + i * 4.8f, by + 1.1f, 4.0f, 3.5f, WithAlpha(on ? lensOn[i] : kMenuCardColor, a), 1.5f);
        ui.DrawQuadRounded(bx + kBodyW / 2.0f - 1.2f, by + kBodyH - 1.8f, 2.4f, 2.2f, WithAlpha(kMenuCardColor, a), 1.1f); // (the nose)
        const UiFontHandle font = m_resources->cardFont;
        ui.DrawText(font, kArLabel, bx + kBodyW + 3.0f,
                    y + kChipH / 2.0f - ui.GetFontPHeight(font) / 2.0f - ui.GetFontPStart(font), 1.0f, ink);
    }
    // Filter: all games, or only those with a color pack (the cards' badge).
    {
        const bool packs = m_library && m_library->IsOnlyPacks();
        constexpr float kHalf = kFilterW / 2.0f;
        ui.DrawQuadRounded(kFilterX + ox, kChipY + oy, kFilterW, kChipH, WithAlpha(kMenuCardColor, a), kChipH / 2.0f);
        ui.DrawQuadRounded(kFilterX + (packs ? kHalf : 0.0f) + 1.0f + ox, kChipY + 1.0f + oy, kHalf - 2.0f, kChipH - 2.0f,
                           WithAlpha({1.0f, 0.79f, 0.34f, 0.2f}, a), (kChipH - 2.0f) / 2.0f);
        const UiFontHandle font = m_resources->cardFont;
        const float tw = ui.GetTextWidth(font, kFilterAll);
        ui.DrawText(font, kFilterAll, kFilterX + (kHalf - tw) / 2.0f + ox,
                    kChipY + kChipH / 2.0f - ui.GetFontPHeight(font) / 2.0f - ui.GetFontPStart(font) + oy, 1.0f,
                    WithAlpha(packs ? kMenuDimTextColor : kMenuSelectionColor, a));
        // Share the pixel-aligned indicator with the cards.
        DrawColorPackDots(ui, kFilterX + kHalf + ox, kChipY + oy, kHalf, kChipH,
                          3.4f, 4.6f, a * (packs ? 1.0f : 0.55f));
    }
    // Filtered down to nothing.
    if (m_library && m_library->Games().empty() && (m_library->IsOnlyPacks() || !m_library->Search().empty()))
    {
        const char *text = !m_library->Search().empty() ? "No matching games" : m_library->CheckingPacks() ? kLookingForPacks : kNoPacks;
        const UiFontHandle font = m_resources->bodyFont;
        const float tw = ui.GetTextWidth(font, text);
        ui.DrawText(font, text, kContentX + (kContentWidth - tw) / 2.0f + ox,
                    kContentTop + kContentHeight / 2.0f - ui.GetFontPHeight(font) / 2.0f - ui.GetFontPStart(font) + oy, 1.0f,
                    WithAlpha(kMenuDimTextColor, a));
    }
    // Sort: A-Z or Recent.
    {
        const char *label = m_library ? ThumbnailLibrary::SortLabel(m_library->GetSortMode()) : kSortAz;
        const UiFontHandle font = m_resources->cardFont;
        ui.DrawQuadRounded(kSortX + ox, kChipY + oy, kSortW, kChipH, WithAlpha(kMenuCardColor, a), kChipH / 2.0f);
        const float tw = ui.GetTextWidth(font, label);
        ui.DrawText(font, label, kSortX + (kSortW - tw) / 2.0f + ox,
                    kChipY + kChipH / 2.0f - ui.GetFontPHeight(font) / 2.0f - ui.GetFontPStart(font) + oy, 1.0f,
                    WithAlpha(kMenuTextColor, a));
    }
    } // Library-only AR/filter/sort chips
    if (m_recentView && m_library && m_library->Games().empty())
    {
        const char *message = "No recently played games yet";
        const UiFontHandle font = m_resources->bodyFont;
        ui.DrawText(font, message, kContentX,
                    kContentTop + kContentHeight / 2.0f - ui.GetFontPHeight(font) / 2.0f - ui.GetFontPStart(font),
                    1.0f, WithAlpha(kMenuDimTextColor, a));
    }
    ui.DrawQuadRounded(kChipX + ox, kChipY + oy, kChipW, kChipH, WithAlpha(kMenuCardColor, a), kChipH / 2.0f);
    const bool list = m_grid->IsListView();
    constexpr float kHalf = kChipW / 2.0f, kIcon = 8.0f;
    const float activeX = kChipX + (list ? 0.0f : kHalf) + 1.0f;
    ui.DrawQuadRounded(activeX + ox, kChipY + 1.0f + oy, kHalf - 2.0f, kChipH - 2.0f,
                       WithAlpha({1.0f, 0.79f, 0.34f, 0.2f}, a), (kChipH - 2.0f) / 2.0f);
    if (m_resources->icons)
    {
        m_resources->icons->Draw(ui, UiIconId::RomList, kChipX + (kHalf - kIcon) / 2.0f + ox, kChipY + (kChipH - kIcon) / 2.0f + oy,
                                 kIcon, a, list ? kMenuSelectionColor : kMenuDimTextColor);
        m_resources->icons->Draw(ui, UiIconId::Palette, kChipX + kHalf + (kHalf - kIcon) / 2.0f + ox,
                                 kChipY + (kChipH - kIcon) / 2.0f + oy, kIcon, a, list ? kMenuDimTextColor : kMenuSelectionColor);
    }
    DrawSortMenu(ui, ox, oy, a);
}

void LibraryPage::HandlePointer(const MenuPointer &pointer)
{
    if (m_sortOpen)
    {
        const int row = static_cast<int>((pointer.y - kPopupY - 4.0f) / kPopupRow);
        const bool inside = pointer.x >= kPopupX && pointer.x <= kPopupX + kPopupW &&
                            pointer.y >= kPopupY + 4.0f && pointer.y < kPopupY + 4.0f + kPopupRow * kPickerCount;
        if (inside && row >= 0 && row < kPickerCount)
        {
            if (pointer.moved || pointer.clicked) m_sortCursor = row;
            if (pointer.clicked) { m_sortPointerConsumed = true; ApplySort(row); }
        }
        else if (pointer.clicked) { m_sortPointerConsumed = true; DismissOverlay(); }
        return;
    }
    const float searchX=(ShowsArChip()?kArX:kFilterX)-4.0f-kSearchW;
    if (!m_recentView && m_grid && pointer.clicked && pointer.x>=searchX && pointer.x<=searchX+kSearchW &&
        pointer.y>=kChipY && pointer.y<=kChipY+kChipH)
    {
        m_sortPointerConsumed=true;
        OpenSearch();
        return;
    }
    if (!m_recentView && ShowsArChip() && pointer.clicked && pointer.x >= kArX && pointer.x <= kArX + kArW && pointer.y >= kChipY &&
        pointer.y <= kChipY + kChipH)
    {
        ToggleAr();
        return;
    }
    if (!m_recentView && m_grid && pointer.clicked && pointer.x >= kFilterX && pointer.x <= kFilterX + kFilterW && pointer.y >= kChipY &&
        pointer.y <= kChipY + kChipH)
    {
        const bool wantPacks = pointer.x >= kFilterX + kFilterW / 2.0f;
        if (m_library && wantPacks != m_library->IsOnlyPacks())
            ToggleFilter();
        return;
    }
    if (!m_recentView && m_grid && pointer.clicked && pointer.x >= kSortX && pointer.x <= kSortX + kSortW && pointer.y >= kChipY &&
        pointer.y <= kChipY + kChipH)
    {
        ToggleSort();
        return;
    }
    if (m_grid && pointer.clicked && pointer.x >= kChipX && pointer.x <= kChipX + kChipW && pointer.y >= kChipY &&
        pointer.y <= kChipY + kChipH)
    {
        const bool wantList = pointer.x < kChipX + kChipW / 2.0f;
        if (wantList != m_grid->IsListView())
            ToggleView();
        return;
    }
    if (m_grid) m_grid->RefreshLabels(); // before hit-testing possibly reordered games
    MenuPage::HandlePointer(pointer);
}
