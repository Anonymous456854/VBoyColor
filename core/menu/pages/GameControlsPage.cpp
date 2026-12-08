#include "menu/pages/GameControlsPage.h"
#include "input/TouchControls.h"
#include "io/GameControls.h"
#include "io/Platform.h"
#include "menu/ThumbnailLibrary.h"
#include "menu/pages/AppMenuLayout.h"

#include <algorithm>
#include "menu/pages/EmulatorButtonMapPage.h"

void GameControlsPage::Init(UiRenderer &ui, const UiMenuResources &resources)
{
    m_res = &resources;
    m_platform = resources.platform;
    m_list = MakeList(ui, resources);
    m_menu.MenuItems.push_back(m_list);
    m_menu.Init();
    m_menu.BackPress = [this]() { if (libraryPage) Navigate(libraryPage, -1); };
}

void GameControlsPage::Open(const std::string &game, const std::string &title)
{
    m_game = game;
    m_title = title;
    m_rebuild = true;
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
    if (m_res->thumbnails)
        for (const auto &game : m_res->thumbnails->Games())
            if (game.rom.name == m_game)
            {
                m_tag = static_cast<int>(game.tag);
                m_score = game.score;
                break;
            }

    m_list->AddHeader("Library details");
    m_tagEntry = m_list->AddEntry("Category", [this](MenuItem *) { ChangeTag(1); },
                                  [this](MenuItem *) { ChangeTag(-1); },
                                  [this](MenuItem *) { ChangeTag(1); }, UiIconId::RomList);
    m_scoreEntry = m_list->AddEntry("Score", [this](MenuItem *) { ChangeScore(5); },
                                    [this](MenuItem *) { ChangeScore(-5); },
                                    [this](MenuItem *) { ChangeScore(5); }, UiIconId::Trophy);
    m_list->AddEntry("Clear score", [this](MenuItem *) { ClearScore(); },
                     nullptr, nullptr, UiIconId::Reset);
    UpdateDetailsLabels();
    m_list->AddSpacer(kGroupGap);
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
}

void GameControlsPage::UpdateDetailsLabels()
{
    if (m_tagEntry)
        m_tagEntry->SetValue(ThumbnailLibrary::TagLabel(static_cast<ThumbnailLibrary::Tag>(m_tag)));
    if (m_scoreEntry)
        m_scoreEntry->SetValue(m_score < 0 ? "Unrated" : std::to_string(m_score) + " / 100");
}

void GameControlsPage::SaveDetails()
{
    if (m_res && m_res->thumbnails && !m_game.empty())
        m_res->thumbnails->SetMetadata(m_game, static_cast<ThumbnailLibrary::Tag>(m_tag), m_score);
    UpdateDetailsLabels();
}

void GameControlsPage::ChangeTag(int delta)
{
    m_tag = (m_tag + delta + 4) % 4;
    SaveDetails();
}

void GameControlsPage::ChangeScore(int delta)
{
    // Start at the midpoint so a first click is useful, then use 5-point
    // adjustments on the Left/Right buttons (0 to 100 inclusive).
    m_score = m_score < 0 ? 50 : std::clamp(m_score + delta, 0, 100);
    SaveDetails();
}

void GameControlsPage::ClearScore()
{
    m_score = -1;
    SaveDetails();
}
