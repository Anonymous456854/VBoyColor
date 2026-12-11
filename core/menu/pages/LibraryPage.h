#pragma once
#include "menu/MenuPage.h"

#include <memory>

class LibraryGrid;
class ThumbnailLibrary;
class Emulator;
class AppMenu;
struct AppSettings;
class Platform;

// The library: every ROM in the ROMs folder as a card with its thumbnail
// (see ThumbnailLibrary, LibraryGrid) - or as a list (Y). Picking one loads
// it with its colors and starts it. The chips at the top: AR - the room
// around the screen, on headsets with passthrough (also on the Adjust screen
// page) -, all games or only those with a color pack, A-Z or recent first
// (X), list or cards (Y).
// Without a ROMs folder (Android, after "Change ROMs folder") or without
// ROMs, it says so instead.
class GameControlsPage;
class TextInputPage;

class LibraryPage : public MenuPage
{
public:
    explicit LibraryPage(bool recentView = false) : m_recentView(recentView) {}

    // Where holding a game's card goes (its own controls).
    GameControlsPage *gameControlsPage = nullptr;
    TextInputPage *searchInputPage = nullptr;

    void Init(UiRenderer &ui, const UiMenuResources &resources) override;
    void OnShow() override;
    void SetFocused(bool focused) override;
    bool DismissOverlay() override;
    void InvalidateGridLabels();
    void ResetSelection() override {}
    std::string Title() const override { return m_recentView ? "Recents" : "Library"; }
    std::string Subtitle() const override;
    std::vector<MenuHint> Hints() const override;
    void Update(uint32_t *buttonState, uint32_t *lastButtonState, float deltaSeconds) override;
    void Draw(UiRenderer &ui, int transitionDirX, int transitionDirY, float moveProgress, float moveDist,
              float fadeProgress) override;
    void HandlePointer(const MenuPointer &pointer) override;
    void PressExtra() override; // VB Select / Quest left stick click / footer Edit

private:
    const bool m_recentView = false; // separate sidebar view, shared art/history
    void Play(int game);
    void ToggleView();
    void ToggleSort();
    void ApplySort(int index);
    void OpenSearch();
    void ApplySearch(const std::string &query);
    void DrawSortMenu(UiRenderer &ui, float ox, float oy, float alpha);
    bool m_sortOpen = false;
    bool m_vbSelectPending = false;
    bool m_sortPointerConsumed = false;
    int m_sortCursor = 0;
    void EditSelected();
    void ToggleFilter();
    void ToggleAr();
    bool ShowsArChip() const;
    bool HasGames() const;

    std::shared_ptr<LibraryGrid> m_grid;
    // One-shot return marker for score/category/per-game control editing.
    bool m_returningFromGameDetails = false;
    std::shared_ptr<MenuList> m_emptyList; // (no ROMs folder / no ROMs)
    std::shared_ptr<MenuList::Entry> m_pickEntry;
    ThumbnailLibrary *m_library = nullptr;
    Emulator *m_emulator = nullptr;
    AppMenu *m_appMenu = nullptr;
    AppSettings *m_settings = nullptr;
    Platform *m_platform = nullptr;
};
