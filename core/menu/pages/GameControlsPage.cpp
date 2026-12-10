#include "menu/pages/GameControlsPage.h"
#include "input/TouchControls.h"
#include "io/GameControls.h"
#include "io/Platform.h"
#include "menu/ThumbnailLibrary.h"
#include "menu/pages/AppMenuLayout.h"

#include <algorithm>
#include <charconv>
#include <system_error>
#include "menu/pages/EmulatorButtonMapPage.h"
#include "menu/pages/TextInputPage.h"

void GameControlsPage::Init(UiRenderer &ui, const UiMenuResources &resources)
{
    m_res = &resources;
    m_platform = resources.platform;
    m_list = MakeList(ui, resources);
    m_menu.MenuItems.push_back(m_list);
    m_menu.Init();
    m_menu.BackPress = [this]() { if (libraryPage) Navigate(libraryPage, -1); };
}

std::string GameControlsPage::Subtitle() const
{
    if (m_res && m_res->thumbnails && m_res->thumbnails->MetadataSaveFailed())
        return "Save failed - edit again to retry";
    return m_title;
}

void GameControlsPage::Open(const std::string &game, const std::string &title)
{
    m_game = game;
    m_title = title;
    m_rebuild = true;
    m_invalidScore = false;
    m_focusScoreOnReturn = false;
}

void GameControlsPage::Update(uint32_t *buttonState, uint32_t *lastButtonState, float deltaSeconds)
{
    if (m_rebuild)
        Rebuild();
    MenuPage::Update(buttonState, lastButtonState, deltaSeconds);
}

void GameControlsPage::Rebuild()
{
    m_rebuild = false;
    if (!m_list || !m_platform)
        return;
    ButtonMapper::MappedButtons own[16];
    const bool ownButtons = GameControls::Load(*m_platform, m_game, own);
    m_list->Clear();

    m_tag = 0;
    m_score = -1;
    m_favorite = false;
    if (m_res->thumbnails)
        for (const auto &game : m_res->thumbnails->Games())
            if (game.rom.name == m_game)
            {
                m_tag = static_cast<int>(game.tag);
                m_score = game.score;
                m_favorite = game.favorite;
                break;
            }

    m_list->AddHeader("Library details");
    m_tagEntry = m_list->AddEntry("Category", [this](MenuItem *) { ChangeTag(1); },
                                  [this](MenuItem *) { ChangeTag(-1); },
                                  [this](MenuItem *) { ChangeTag(1); }, UiIconId::RomList);
    m_scoreEntry = m_list->AddEntry("Score", [this](MenuItem *) { OpenScoreEditor(); },
                                    nullptr, nullptr, UiIconId::Trophy);
    m_scoreEntry->opensPage = true;
    m_list->AddEntry("Clear score", [this](MenuItem *) { ClearScore(); },
                     nullptr, nullptr, UiIconId::Reset);
    m_favoriteEntry = m_list->AddEntry("Favorite Game", [this](MenuItem *) { ToggleFavorite(); },
                                      [this](MenuItem *) { ToggleFavorite(); },
                                      [this](MenuItem *) { ToggleFavorite(); }, UiIconId::None);
    UpdateDetailsLabels();
    m_list->AddSpacer(kGroupGap);
#ifdef _WIN32
    m_list->AddHeader("Emulation (next launch)");
    m_coreEntry = m_list->AddEntry("Core", [this](MenuItem *) { ChangeCore(1); },
        [this](MenuItem *) { ChangeCore(-1); }, [this](MenuItem *) { ChangeCore(1); }, UiIconId::Settings);
    RefreshCoreLabel();
    m_list->AddSpacer(kGroupGap);
#endif
    m_list->AddHeader("Gamepad controls");

    m_list->AddEntry("Button mapping", [this](MenuItem *)
                     {
                         if (!buttonMapPage)
                             return;
                         buttonMapPage->OpenFor(m_game, m_title, this);
                         buttonMapPage->sidebarItem = sidebarItem; // (still the library's)
                         Navigate(buttonMapPage, 1);
                     }, nullptr, nullptr, UiIconId::Mapping)
        ->SetValue(ownButtons ? "Its own" : "General");
    if (ownButtons)
        m_list->AddEntry("Use the general mapping", [this](MenuItem *)
                         {
                             GameControls::Forget(*m_platform, m_game);
                             if (m_res->gameControls)
                                 m_res->gameControls->Reload(*m_platform);
                             m_rebuild = true;
                         }, nullptr, nullptr, UiIconId::ResetView);

    // The phone: where its on-screen controls are.
    if (m_res->editTouchControls)
    {
        const bool ownTouch = TouchControls::HasGameLayout(*m_platform, m_game);
        m_list->AddSpacer(kGroupGap);
        m_list->AddEntry("Touch controls", [this](MenuItem *) { m_res->editTouchControls(m_game); }, nullptr, nullptr,
                         UiIconId::Move)
            ->SetValue(ownTouch ? "Its own - Edit" : "General - Edit");
        if (ownTouch && m_res->forgetTouchControls)
            m_list->AddEntry("Use the general touch controls", [this](MenuItem *)
                             {
                                 m_res->forgetTouchControls(m_game);
                                 m_rebuild = true;
                             }, nullptr, nullptr, UiIconId::ResetView);
    }
    m_list->ResetSelection();
    if (m_focusScoreOnReturn && m_scoreEntry)
    {
        m_scoreEntry->Select(); // keep the focus on Score after entering it
        m_focusScoreOnReturn = false;
    }
}

void GameControlsPage::RefreshCoreLabel()
{
    if (!m_coreEntry || !m_platform) return;
    const CoreChoice choice = ReadCoreChoice(*m_platform, m_game);
    m_coreEntry->SetValue(choice == CoreChoice::Shrooms && (!m_res->emulator || !m_res->emulator->ShroomsAvailable())
                         ? "Shrooms (DLL missing)" : CoreChoiceLabel(choice));
}

void GameControlsPage::ChangeCore(int delta)
{
    if (!m_platform || m_game.empty()) return;
    const int next = (static_cast<int>(ReadCoreChoice(*m_platform, m_game)) + delta + 3) % 3;
    if (WriteCoreChoice(*m_platform, static_cast<CoreChoice>(next), m_game)) RefreshCoreLabel();
    else if (m_coreEntry) m_coreEntry->SetValue("Save failed");
}

void GameControlsPage::UpdateDetailsLabels()
{
    if (m_tagEntry)
        m_tagEntry->SetValue(ThumbnailLibrary::TagLabel(static_cast<ThumbnailLibrary::Tag>(m_tag)));
    if (m_scoreEntry)
        m_scoreEntry->SetValue(m_invalidScore ? "Invalid: enter 0-100" :
                               m_score < 0 ? "Unrated" : std::to_string(m_score) + " / 100");
    if (m_favoriteEntry)
        m_favoriteEntry->SetValue(m_favorite ? "On" : "Off");
}

void GameControlsPage::SaveDetails()
{
    if (m_res && m_res->thumbnails && !m_game.empty())
        m_res->thumbnails->SetMetadata(m_game, static_cast<ThumbnailLibrary::Tag>(m_tag), m_score, m_favorite);
    UpdateDetailsLabels();
}

void GameControlsPage::ChangeTag(int delta)
{
    m_tag = (m_tag + delta + 4) % 4;
    SaveDetails();
}

void GameControlsPage::ToggleFavorite()
{
    m_favorite = !m_favorite;
    SaveDetails();
}

void GameControlsPage::OpenScoreEditor()
{
    if (!scoreInputPage)
        return;
    // Reuse the existing VR-friendly on-screen keyboard and PC typing.
    // Text is not saved until Done is pressed. B cancels the edit.
    scoreInputPage->back = this;
    scoreInputPage->sidebarItem = sidebarItem;
    scoreInputPage->Open("Game score (0-100)", m_score < 0 ? "" : std::to_string(m_score),
                         false, [this](const std::string &text) { AcceptScoreText(text); });
    m_focusScoreOnReturn = true;
    Navigate(scoreInputPage, 1);
}

void GameControlsPage::AcceptScoreText(const std::string &text)
{
    // Blank means unrated. Invalid input never silently changes the score
    // or overwrites portable BoxArt/metadata.tsv.
    const size_t first = text.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
    {
        m_score = -1;
        m_invalidScore = false;
        SaveDetails();
        return;
    }
    const size_t last = text.find_last_not_of(" \t\r\n") + 1;
    int value = -1;
    const char *begin = text.data() + first, *end = text.data() + last;
    const auto parsed = std::from_chars(begin, end, value);
    if (parsed.ec != std::errc() || parsed.ptr != end || value < 0 || value > 100)
    {
        m_invalidScore = true;
        return;
    }
    m_invalidScore = false;
    m_score = value;
    SaveDetails();
}

void GameControlsPage::ClearScore()
{
    m_score = -1;
    m_invalidScore = false;
    SaveDetails();
}
