#pragma once
#include "menu/MenuPage.h"

#include <memory>
#include <string>

class EmulatorButtonMapPage;
class TextInputPage;
class Platform;

// One game's own controls (Library: hold its card): its button mapping and,
// on a phone, where its touch controls are - each the general one
// (Settings) until changed here, and back to it with "Use the general ...".
// Kept with the settings: <game>.buttons (GameControls), <game>.touch
// (TouchControls).
class GameControlsPage : public MenuPage
{
public:
    MenuPage *libraryPage = nullptr;
    EmulatorButtonMapPage *buttonMapPage = nullptr;
    TextInputPage *scoreInputPage = nullptr;

    void Init(UiRenderer &ui, const UiMenuResources &resources) override;
    std::string Title() const override { return "Game details"; }
    std::string Subtitle() const override;
    void OnShow() override { Rebuild(); }
    void Update(uint32_t *buttonState, uint32_t *lastButtonState, float deltaSeconds) override;

    // The game (RomEntry::name, and its title as shown) - call before navigating here.
    void Open(const std::string &game, const std::string &title);

private:
    void Rebuild();
    void ChangeCore(int delta);
    void RefreshCoreLabel();
    std::shared_ptr<MenuList::Entry> m_coreEntry;
    void ChangeTag(int delta);
    void ToggleFavorite();
    void OpenScoreEditor();
    void AcceptScoreText(const std::string &typed);
    void ClearScore();
    void SaveDetails();
    void UpdateDetailsLabels();

    const UiMenuResources *m_res = nullptr;
    Platform *m_platform = nullptr;
    std::shared_ptr<MenuList> m_list;
    std::shared_ptr<MenuList::Entry> m_tagEntry, m_scoreEntry, m_favoriteEntry;
    int m_tag = 0; // 0 unassigned, 1 Official, 2 Unreleased, 3 Homebrew
    int m_score = -1; // unset or 0..100
    bool m_favorite = false;
    bool m_invalidScore = false;
    bool m_focusScoreOnReturn = false;
    std::string m_game, m_title;
    bool m_rebuild = false;
};
