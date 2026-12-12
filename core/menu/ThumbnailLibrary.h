#pragma once

#include "emu/Emulator.h"
#include "gfx/UiRenderer.h"
#include "io/Platform.h"

#include <cstdint>
#include <deque>
#include <future>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

struct AppSettings;

// The library's games and their thumbnails - each game's title screen in
// the colors it starts with, made on this device by running the game (see
// Emulator::GiveThumbnailInput and ThumbnailRecipes.h), so nothing of any
// game ships with the app.
//
// Made once and kept in the ROMs folder (States/library.thumbs). Each one
// is filed with what it was made from - its recipe, its colors, its color
// pack - and made again when any of that changes (a new pack, the game's
// colors changed in Settings, a new version of the app's recipes).
//
// Library cover priority:
//   1. A matching user-owned roms/BoxArt/<ROM filename stem>.png/.jpg/.jpeg
//   2. Optional libretro remote cover, only when Download box art is ON
//   3. Generated square Virtual Boy title-screen fallback.
// "Make thumbnails again" only rebuilds generated screens; manual images
// and stored game tags/scores are never changed.
// Cover images are decoded off-thread. Everything else waits for the menu:
// generating title screens, showing new cards, writing the cache.
//
// Everything else here runs on the render thread (Android's file access
// needs it); the emulation itself runs on the emulator's own thread.
class ThumbnailLibrary
{
public:
    static constexpr uint32_t kWidth = Emulator::kPreviewWidth;
    static constexpr uint32_t kHeight = kWidth; // Square 384x384 cover textures

    enum class Tag { None = 0, Official, Unreleased, Homebrew };
    enum class SortMode { Az = 0, Recent, Official, Unreleased, Homebrew, Score, Count };
    static const char *TagLabel(Tag tag);
    static const char *SortLabel(SortMode mode);

    struct Game
    {
        RomEntry rom;
        std::string title;   // the name up to its first " (" - "Mario Clash"
        std::string details; // the rest - "(Japan, USA)"
        bool hasPack = false;     // it has a color pack (as last known - see packChecked)
        bool packChecked = false; // ...checked this session
        bool ready = false;   // `texture` shows its thumbnail (or box art)
        bool showingBox = false; // ...its box art
        int order = 0;           // its place A-Z (the ROMs folder's order)
        Tag tag = Tag::None;
        Tag defaultTag = Tag::None; // computed once at ROM scan, never written automatically
        int score = -1; // Unrated; 0..100 otherwise
        bool favorite = false;
        std::string searchName; // ASCII-folded filename, built once on scan
        bool searchMatches = true;
        std::string metadataId; // content fingerprint, independent of filename
        bool identityChecked = false;
        bool failed = false;  // it couldn't be made
        UiImageHandle texture;
    };

    void Init(UiRenderer &ui, Platform &platform, Emulator &emulator, const AppSettings &settings);
    // Reads the ROMs folder again. Saved thumbnails show over the next
    // frames; missing or outdated ones get made while the menu is open.
    void Rescan();
    // Flush work using old paths before the desktop changes folder roots.
    bool PrepareFolderChange();
    void ReloadFolders(bool gamesChanged);
    // Once per app frame, outside rendering (it uploads textures). allowed:
    // the menu is open - thumbnails are only made (and shown, and saved)
    // then; box art downloads either way.
    void Update(bool allowed);

    // The games shown, in order (all of them, or only those with a color
    // pack - see SetOnlyPacks).
    struct GameList
    {
        const Game *first = nullptr;
        size_t count = 0;
        size_t size() const { return count; }
        bool empty() const { return count == 0; }
        const Game &operator[](size_t i) const { return first[i]; }
        const Game *begin() const { return first; }
        const Game *end() const { return first + count; }
    };
    GameList Games() const { return {m_games.data(), m_shownCount}; }
    // Every game in the ROMs folder, shown or not.
    size_t AllCount() const { return m_games.size(); }
    // A shown game's index in Games() (-1: not there, or filtered out).
    int IndexOf(const std::string &name) const;
    // Checks a game's thumbnail again - e.g. its colors changed - and makes
    // it again if it's outdated.
    void Recheck(const std::string &name);
    // Makes every thumbnail again.
    void RebuildAll();
    // The games A-Z, or the last played first (then the rest A-Z) - the
    // order Games() lists them in.
    void SetSortMode(SortMode mode);
    void SetSearch(const std::string &query);
    const std::string &Search() const { return m_search; }
    SortMode GetSortMode() const { return m_sortMode; }
    void SetSortRecent(bool recent) { SetSortMode(recent ? SortMode::Recent : SortMode::Az); }
    bool IsSortRecent() const { return m_sortMode == SortMode::Recent; }
    // Dedicated Recently played sidebar page. Uses the existing recent.txt
    // history, without changing the Library's saved sort choice.
    void SetRecentView(bool enabled);
    bool IsRecentView() const { return m_recentView; }
    void EnsureMetadataIdentity(const std::string &name);
    void SetMetadata(const std::string &name, Tag tag, int score, bool favorite, bool categoryChanged = true);
    bool MetadataSaveFailed() const { return m_metadataDirty; }
    // Only the games with a color pack. Which ones have one is known from
    // last time, and checked again (one game a frame while the menu's open)
    // - so a new pack shows its game within a moment.
    void SetOnlyPacks(bool onlyPacks);
    bool IsOnlyPacks() const { return m_onlyPacks; }
    // Games whose pack isn't checked yet this session.
    bool CheckingPacks() const { return !m_packQueue.empty() || (m_check.valid() && m_checkIsPack); }
    // Bumped whenever Games() changes (rescan, order) - for anything that
    // keeps per-game data by index.
    int Version() const { return m_version; }
    // Box art instead of title screens (downloaded as needed).
    void SetBoxArt(bool boxArt);
    // Box art is being downloaded right now.
    bool Downloading() const { return m_card.valid() || !m_downloading.empty(); }
    // A thumbnail is being made right now.
    bool Making() const { return !m_making.empty(); }
    // Games still to check or make (0: all done) - not counting those
    // waiting for their box art.
    int Remaining() const;

private:
    struct Saved
    {
        std::string key; // what it was made from (see Check)
        bool hasPack = false;
        std::vector<uint8_t> png;
    };
    void LoadArchive();
    void SaveArchive();
    void LoadMetadata();
    bool SaveMetadata();
    void LoadRecent();
    bool m_metadataDirty = false;
    bool m_metadataReadFailed = false;
    void ApplyMetadataIdentity(Game &game, const std::string &id);
    // Starts checking the next game waiting (see m_check): whether it has a
    // pack, and what its title screen would be made from.
    void CheckNext();
    void Upload(Game &game, const std::vector<uint8_t> &rgb, bool box);
    Game *Find(const std::string &name);
    // What a game's card should show: its box art (box mode, and it has
    // one), else its title screen - nullptr if neither is here yet.
    const Saved *ShownFor(const std::string &name, bool &box) const;
    // Manual covers load first; optional remote covers download only when
    // no matching user file exists (converted off the render thread).
    void DownloadNext();
    void FinishCard();
    // A game's card should show its box art: box art's on, and it has (or
    // may yet get) one. Waiting: ...and it hasn't come yet - its title
    // screen isn't made unless it turns out there's none.
    bool WantsBoxArt(const std::string &name) const;
    bool WaitingForBoxArt(const std::string &name) const;
    // Box art still downloading or to download.
    bool BoxArtToCome() const;

    UiRenderer *m_ui = nullptr;
    Platform *m_platform = nullptr;
    Emulator *m_emulator = nullptr;
    const AppSettings *m_settings = nullptr;

    std::vector<Game> m_games;
    std::vector<UiImageHandle> m_spareTextures; // of games no longer in the folder
    std::unordered_map<std::string, Saved> m_saved; // by RomEntry::name
    std::deque<std::string> m_decodeQueue;          // saved thumbnails still to show
    std::deque<std::string> m_checkQueue;           // games still to check
    std::string m_making, m_makingKey;              // the one being made
    bool m_makingHasPack = false;
    bool m_archiveDirty = false;
    int m_framesSinceSave = 0;

    // Last played first (States/recent.txt, a name per line) - noticed in
    // Update whenever the emulator's game changes.
    void Sort();
    void NotePlayed(const std::string &name);
    std::vector<std::string> m_recent;
    std::string m_lastPlayed;
    SortMode m_sortMode = SortMode::Az;
    std::string m_search;
    bool m_recentView = false; // only show games actually played
    struct Metadata { Tag tag = Tag::None; int score = -1; bool favorite = false; bool hasTagOverride = false; };
    std::unordered_map<std::string, Metadata> m_metadata;
    // Manual covers by exact ROM filename stem (png/jpg/jpeg).
    std::unordered_map<std::string, std::string> m_localBoxPaths;
    int m_version = 0;

    // Only the games with a pack: the others are sorted after them, past
    // m_shownCount.
    bool m_onlyPacks = false;
    size_t m_shownCount = 0;
    // Notes what a check found (and keeps it in the file); the order's
    // fixed at the end of Update (m_resort), as games are found by pointer.
    void SetHasPack(Game &game, bool hasPack);
    void CheckPackNext();
    std::deque<std::string> m_packQueue; // games whose pack is still to check (only while m_onlyPacks)
    bool m_resort = false;

    // After the final local/network cover has been processed, stop scanning
    // the entire ROM list every frame. Reset on rescan and toggles.
    bool m_coverScanExhausted = false;
    bool m_waitingForCover = false; // no eligible title-screen checks until a cover/queue change
    bool m_boxArt = true; // remote downloads enabled; manual files ALWAYS show
    bool m_downloadsUnavailable = false;
    std::string m_downloading; // remote request in progress
    std::vector<std::string> m_noBoxArt; // local/remote missing or invalid this session
    // A cover being converted off-thread. The source marker ensures a
    // downloaded cover can never replace a manually supplied one.
    struct Card
    {
        std::string name;
        std::vector<uint8_t> png; // empty: failed to load
        bool manual = false;
    };
    std::future<Card> m_card;

    // A game's check (CheckNext, CheckPackNext) runs on a thread of its own:
    // reading its ROM, its colors and finding its pack go through the
    // system's folder access - on Android a tenth of a second or more per
    // game, which on the render thread made the library stutter for seconds
    // after the app started. One at a time; FinishCheck takes in what it found.
    struct Checked
    {
        std::string name;
        bool packOnly = false; // only whether it has a pack (CheckPackNext)
        bool read = false;     // its ROM could be read
        bool hasPack = false;
        std::string identity;
        std::string key;       // what its title screen would be made from
        Emulator::ThumbnailInput input;
    };
    void FinishCheck(Checked checked);
    std::future<Checked> m_check;
    bool m_checkIsPack = false;
    std::optional<Checked> m_toMake; // checked, its title screen to make once the worker's free
    std::future<bool> m_saving;      // the file being written (SaveArchive)
    int m_archiveRetryDelay = 0;
    bool m_discardDownload = false;
};
