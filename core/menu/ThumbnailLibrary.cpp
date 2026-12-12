#include "menu/ThumbnailLibrary.h"

#include "emu/ThumbnailRecipes.h"
#include "emu/TileColorPack.h"
#include "io/Settings.h"

#include <stb_image.h>       // (implementation in VulkanRenderer.cpp)
#include <stb_image_write.h> // (implementation in Emulator.cpp)

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace
{
    std::string FoldSearch(std::string text)
    {
        for (char &c : text) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c-'A'+'a');
        return text;
    }

    // Where the thumbnails are kept: one file, so the ROMs folder isn't
    // searched once per game (slow through Android's folder access).
    constexpr const char *kArchiveName = "library.thumbs";
    constexpr const char *kRecentName = "recent.txt";
    constexpr char kArchiveMagic[8] = {'V', 'B', 'C', 'T', 'H', 'U', 'M', '1'};
    // Part of every thumbnail's key: bump it when the thumbnails themselves
    // should change (how they're made or colored), to make them all again.
    constexpr int kThumbnailFormat = 3; // refresh generated cards only

    // At most this many saved thumbnails decoded and uploaded per frame.
    constexpr int kDecodesPerFrame = 2;
    // Unsaved thumbnails are written at the latest after this many frames.
    constexpr int kSaveEveryFrames = 1800;

    // Manual artwork takes precedence over downloaded or generated images.
    // Keep separate cache identity tags even though both covers share one
    // archive slot, so enabling downloads can never hide a user's cover.
    constexpr const char *kBoxPrefix = "box/";
    constexpr const char *kLocalKey = "local-square-v1";
    constexpr const char *kRemoteKey = "download-square-v1";

    // Optional remote art source: the same libretro thumbnail service as
    // the original app. It is only queried if Settings enables downloads
    // AND the game has no manual BoxArt/<ROM stem> image.
    constexpr const char *kBoxArtUrl =
        "https://raw.githubusercontent.com/libretro-thumbnails/Nintendo_-_Virtual_Boy/master/Named_Boxarts/";

    // Match the actual filenames in Libretro's Virtual Boy Named_Boxarts
    // catalogue (snapshot reviewed with this change). This is only a list
    // of titles, not bundled artwork or a user's game metadata.
    constexpr const char *kRemoteCoverStems[] = {
        "3-D Tetris (USA)",
        "Bound High (Japan) (En) (Proto)",
        "Galactic Pinball (Japan, USA) (En)",
        "Galactic Pinball (Japan, USA)",
        "Golf (USA)",
        "Hyper Fighting (World) (Aftermarket) (Unl)",
        "Hyper Fighting (World) (Beta) (Aftermarket) (Unl)",
        "Innsmouth no Yakata (Japan)",
        "Insmouth no Yakata (Japan)",
        "Jack Bros. (USA)",
        "Jack Bros. no Meiro de Hiihoo! (Japan)",
        "Mario Clash (Japan, USA) (En)",
        "Mario Clash (Japan, USA)",
        "Mario's Tennis (Japan, USA) (En)",
        "Mario's Tennis (Japan, USA)",
        "Nester's Funky Bowling (USA)",
        "Niko-chan Battle (Japan) (Proto)",
        "Panic Bomber (USA)",
        "Red Alarm (Japan)",
        "Red Alarm (USA)",
        "SD Gundam - Dimension War (Japan)",
        "SD Gundam - Dimension War (USA)",
        "Space Invaders - Virtual Collection (Japan)",
        "Space Pinball (Japan) (En) (Proto)",
        "Space Squash (Japan)",
        "StarFox (World) (Demo) (Aftermarket) (Unl)",
        "T_E Virtual Golf (Japan)",
        "Teleroboxer (Japan, USA) (En)",
        "Teleroboxer (Japan, USA)",
        "Tobidase! Panibon (Japan)",
        "V-Tetris (Japan)",
        "V-Tetris (USA)",
        "Vertical Force (Japan)",
        "Vertical Force (USA)",
        "Virtual Bowling (Japan)",
        "Virtual Boy Wario Land (Japan, USA) (En)",
        "Virtual Boy Wario Land (Japan, USA)",
        "Virtual Fishing (Japan)",
        "Virtual Lab (Japan)",
        "Virtual League Baseball (USA)",
        "Virtual Pro Yakyuu '95 (Japan)",
        "Waterworld (USA)",
    };

    std::string CoverBaseKey(std::string stem)
    {
        auto trim = [&stem]()
        {
            while (!stem.empty() && (stem.back() == ' ' || stem.back() == '\t'))
                stem.pop_back();
        };
        trim();
        while (!stem.empty() && (stem.back() == ')' || stem.back() == ']'))
        {
            const size_t at = stem.find_last_of(stem.back() == ')' ? '(' : '[');
            if (at == std::string::npos) break;
            stem.erase(at);
            trim();
        }
        std::string key;
        for (unsigned char c : stem)
        {
            if (c >= 'A' && c <= 'Z') key += static_cast<char>(c - 'A' + 'a');
            else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
                key += static_cast<char>(c);
        }
        if (key == "insmouthmansion" || key == "innsmouthmansion" || key == "insmouthnoyakata")
            return "innsmouthnoyakata";
        return key;
    }

    // Original Virtual Boy release history, not the availability of cover
    // art or a later re-release. Match whole normalized titles; unknown
    // names are not guessed. Source: Planet Virtual Boy's released-game,
    // canceled-game and homebrew catalogues. No personal library data.
    ThumbnailLibrary::Tag DefaultCategory(const std::string &romStem)
    {
        using Tag = ThumbnailLibrary::Tag;
        const std::string key = CoverBaseKey(romStem);
        static constexpr const char *official[] = {
            "3dtetris", "galacticpinball", "golf", "tevirtualgolf",
            "innsmouthnoyakata", "jackbros", "jackbrosnomeirodehiihoo",
            "marioclash", "mariostennis", "nestersfunkybowling", "panicbomber",
            "tobidasepanibon", "redalarm", "sdgundamdimensionwar",
            "spaceinvadersvirtualcollection", "spacesquash", "teleroboxer",
            "vtetris", "verticalforce", "virtualbowling", "virtualboywarioland",
            "virtualfishing", "virtuallab", "virtualleaguebaseball",
            "virtualproyakyuu95", "waterworld"
        };
        static constexpr const char *unreleased[] = {
            "boundhigh", "dragonhopper", "dhopper", "zeroracers",
            "nikochanbattle", "spacepinball", "virtualleaguebaseball2"
        };
        static constexpr const char *homebrew[] = {
            "virtualcolorbreakout", "hyperfighting", "starfox", "faceballremastered"
        };
        for (const char *title : official) if (key == title) return Tag::Official;
        for (const char *title : unreleased) if (key == title) return Tag::Unreleased;
        for (const char *title : homebrew) if (key == title) return Tag::Homebrew;
        return Tag::None;
    }

    std::string RemoteCoverStem(const std::string &romStem)
    {
        // Exact catalogue matches win, including their region/revision.
        const std::string folded = FoldSearch(romStem);
        for (const char *entry : kRemoteCoverStems)
            if (FoldSearch(entry) == folded) return entry;
        const std::string key = CoverBaseKey(romStem);
        const char *best = nullptr;
        int bestScore = -1;
        if (!key.empty())
            for (const char *entry : kRemoteCoverStems)
            {
                if (CoverBaseKey(entry) != key) continue;
                const std::string candidate = FoldSearch(entry);
                // Prefer matching region where possible. For otherwise
                // equivalent names prefer regular (non-beta) box art.
                int score = 0;
                for (const char *tag : {"usa", "japan", "world", "europe"})
                    if (folded.find(tag) != std::string::npos && candidate.find(tag) != std::string::npos)
                        score += 8;
                if (candidate.find("(beta)") == std::string::npos) score += 2;
                if (candidate.find("(en)") == std::string::npos) score += 1;
                if (score > bestScore) { best = entry; bestScore = score; }
            }
        // Unknown names still get the original exact-name download attempt,
        // so covers added to the service later aren't automatically blocked.
        return best ? best : romStem;
    }

    std::string BoxArtUrl(const std::string &name)
    {
        static constexpr char kHex[] = "0123456789ABCDEF";
        std::string url = kBoxArtUrl;
        for (unsigned char ch : name + ".png")
        {
            if (std::strchr("&*/:`<>?\\|\"", ch))
                ch = '_';
            if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') ||
                (ch >= '0' && ch <= '9') || std::strchr("-_.~", ch))
                url += static_cast<char>(ch);
            else
            {
                url += '%';
                url += kHex[ch >> 4];
                url += kHex[ch & 15];
            }
        }
        return url;
    }

    // The box art on a card: fitted whole in the middle, over a blurred,
    // darkened copy of itself filling the rest.
    std::vector<uint8_t> ComposeBoxArt(const uint8_t *rgb, int w, int h, uint32_t outW, uint32_t outH)
    {
        auto sample = [&](float x, float y, int c)
        {
            x = std::clamp(x, 0.0f, static_cast<float>(w - 1));
            y = std::clamp(y, 0.0f, static_cast<float>(h - 1));
            const int x0 = static_cast<int>(x), y0 = static_cast<int>(y);
            const int x1 = std::min(x0 + 1, w - 1), y1 = std::min(y0 + 1, h - 1);
            const float fx = x - x0, fy = y - y0;
            auto at = [&](int px, int py) { return static_cast<float>(rgb[(static_cast<size_t>(py) * w + px) * 3 + c]); };
            return (at(x0, y0) * (1 - fx) + at(x1, y0) * fx) * (1 - fy) + (at(x0, y1) * (1 - fx) + at(x1, y1) * fx) * fy;
        };
        // The background: the art covering the card, small (so blurring is
        // cheap), box-blurred twice, then stretched back up.
        constexpr uint32_t kSmallW = 48, kSmallH = 28;
        const float cover = std::max(static_cast<float>(outW) / w, static_cast<float>(outH) / h);
        std::vector<float> small(kSmallW * kSmallH * 3), blurred(small.size());
        for (uint32_t y = 0; y < kSmallH; ++y)
            for (uint32_t x = 0; x < kSmallW; ++x)
                for (int c = 0; c < 3; ++c)
                {
                    const float sx = ((x + 0.5f) * outW / kSmallW - outW / 2.0f) / cover + w / 2.0f;
                    const float sy = ((y + 0.5f) * outH / kSmallH - outH / 2.0f) / cover + h / 2.0f;
                    small[(y * kSmallW + x) * 3 + c] = sample(sx, sy, c);
                }
        for (int pass = 0; pass < 2; ++pass)
        {
            constexpr int kRadius = 3;
            for (uint32_t y = 0; y < kSmallH; ++y)
                for (uint32_t x = 0; x < kSmallW; ++x)
                    for (int c = 0; c < 3; ++c)
                    {
                        float sum = 0;
                        int count = 0;
                        for (int dy = -kRadius; dy <= kRadius; ++dy)
                            for (int dx = -kRadius; dx <= kRadius; ++dx)
                            {
                                const int px = static_cast<int>(x) + dx, py = static_cast<int>(y) + dy;
                                if (px < 0 || py < 0 || px >= static_cast<int>(kSmallW) || py >= static_cast<int>(kSmallH))
                                    continue;
                                sum += small[(py * kSmallW + px) * 3 + c];
                                ++count;
                            }
                        blurred[(y * kSmallW + x) * 3 + c] = sum / count;
                    }
            small.swap(blurred);
        }
        std::vector<uint8_t> out(static_cast<size_t>(outW) * outH * 3);
        const float fit = std::min(static_cast<float>(outW) / w, static_cast<float>(outH) / h);
        const float fitW = w * fit, fitH = h * fit;
        const float left = (outW - fitW) / 2.0f, top = (outH - fitH) / 2.0f;
        for (uint32_t y = 0; y < outH; ++y)
            for (uint32_t x = 0; x < outW; ++x)
            {
                uint8_t *dst = &out[(static_cast<size_t>(y) * outW + x) * 3];
                const bool inside = x + 0.5f >= left && x + 0.5f < left + fitW && y + 0.5f >= top && y + 0.5f < top + fitH;
                for (int c = 0; c < 3; ++c)
                {
                    float v;
                    if (inside)
                        v = sample((x + 0.5f - left) / fit - 0.5f, (y + 0.5f - top) / fit - 0.5f, c);
                    else
                    {
                        const float sx = std::clamp((x + 0.5f) * kSmallW / outW - 0.5f, 0.0f, kSmallW - 1.0f);
                        const float sy = std::clamp((y + 0.5f) * kSmallH / outH - 0.5f, 0.0f, kSmallH - 1.0f);
                        const int x0 = static_cast<int>(sx), y0 = static_cast<int>(sy);
                        const int x1 = std::min<int>(x0 + 1, kSmallW - 1), y1 = std::min<int>(y0 + 1, kSmallH - 1);
                        const float fx = sx - x0, fy = sy - y0;
                        auto at = [&](int px, int py) { return small[(py * kSmallW + px) * 3 + c]; };
                        v = ((at(x0, y0) * (1 - fx) + at(x1, y0) * fx) * (1 - fy) + (at(x0, y1) * (1 - fx) + at(x1, y1) * fx) * fy) * 0.45f;
                    }
                    dst[c] = static_cast<uint8_t>(std::clamp(v, 0.0f, 255.0f) + 0.5f);
                }
            }
        return out;
    }

    // Generated title screens are pixel art, not photographic covers.
    // Trim only nearly black side margins, preserve all visible title
    // content and use an intentional matte instead of enlarged blur.
    std::vector<uint8_t> ComposeGeneratedCard(const uint8_t *rgb, int w, int h, uint32_t outW, uint32_t outH)
    {
        auto blankColumn = [&](int x)
        {
            for (int y = 0; y < h; ++y)
            {
                const auto *p = rgb + (static_cast<size_t>(y) * w + x) * 3;
                if (std::max({p[0], p[1], p[2]}) > 12) return false;
            }
            return true;
        };
        int left = 0, right = w;
        const int limit = w / 6;
        while (left < limit && blankColumn(left)) ++left;
        while (right > w-limit && blankColumn(right-1)) --right;
        // Keep a small margin around the actual picture.
        left = std::max(0, left-4); right = std::min(w, right+4);
        const int cropW = right-left;
        const float fit = std::min(static_cast<float>(outW)/cropW, static_cast<float>(outH)/h);
        const int dw = std::max(1, static_cast<int>(cropW*fit+0.5f));
        const int dh = std::max(1, static_cast<int>(h*fit+0.5f));
        const int ox = (static_cast<int>(outW)-dw)/2, oy = (static_cast<int>(outH)-dh)/2;
        std::vector<uint8_t> out(static_cast<size_t>(outW)*outH*3);
        // Restrained dark graphite, consistent with the library background.
        for (uint32_t y=0; y<outH; ++y)
            for (uint32_t x=0; x<outW; ++x)
            {
                auto *p = &out[(static_cast<size_t>(y)*outW+x)*3];
                p[0]=15; p[1]=16; p[2]=23;
            }
        for (int y=0; y<dh; ++y)
            for (int x=0; x<dw; ++x)
            {
                const int sx = left+std::min(cropW-1, x*cropW/dw);
                const int sy = std::min(h-1, y*h/dh);
                const auto *src = rgb+(static_cast<size_t>(sy)*w+sx)*3;
                auto *dst = &out[(static_cast<size_t>(y+oy)*outW+x+ox)*3];
                std::memcpy(dst,src,3);
            }
        // Fine separators make remaining letterboxing look deliberate.
        for (int y : {oy-1, oy+dh})
            if (y >= 0 && y < static_cast<int>(outH))
                for (int x=ox; x<ox+dw; ++x)
                {
                    auto *p = &out[(static_cast<size_t>(y)*outW+x)*3];
                    p[0]=38; p[1]=39; p[2]=48;
                }
        return out;
    }

    std::string RomIdentity(uint32_t crc, size_t size)
    {
        char key[64];
        std::snprintf(key, sizeof(key), "id:%08x-%zu", crc, size);
        return key;
    }

    std::vector<uint8_t> EncodePng(const std::vector<uint8_t> &rgb, uint32_t w, uint32_t h)
    {
        std::vector<uint8_t> png;
        stbi_write_png_to_func([](void *ctx, void *data, int size)
                               {
                                   auto *out = static_cast<std::vector<uint8_t> *>(ctx);
                                   out->insert(out->end(), static_cast<uint8_t *>(data), static_cast<uint8_t *>(data) + size);
                               },
                               &png, static_cast<int>(w), static_cast<int>(h), 3, rgb.data(), static_cast<int>(w) * 3);
        return png;
    }

    void SplitName(const std::string &name, std::string &title, std::string &details)
    {
        const size_t at = name.find(" (");
        title = at == std::string::npos ? name : name.substr(0, at);
        details = at == std::string::npos ? std::string() : name.substr(at + 1);
    }

    void AppendLe(std::vector<uint8_t> &out, uint32_t value, int bytes)
    {
        for (int i = 0; i < bytes; ++i)
            out.push_back(static_cast<uint8_t>(value >> (i * 8)));
    }

    bool ReadLe(const std::vector<uint8_t> &in, size_t &at, int bytes, uint32_t &value)
    {
        if (at + bytes > in.size())
            return false;
        value = 0;
        for (int i = 0; i < bytes; ++i)
            value |= static_cast<uint32_t>(in[at + i]) << (i * 8);
        at += bytes;
        return true;
    }

    bool ReadString(const std::vector<uint8_t> &in, size_t &at, std::string &out)
    {
        uint32_t length = 0;
        if (!ReadLe(in, at, 2, length) || at + length > in.size())
            return false;
        out.assign(reinterpret_cast<const char *>(in.data() + at), length);
        at += length;
        return true;
    }

    void AppendString(std::vector<uint8_t> &out, const std::string &text)
    {
        const size_t length = std::min<size_t>(text.size(), 0xffff);
        AppendLe(out, static_cast<uint32_t>(length), 2);
        out.insert(out.end(), text.begin(), text.begin() + static_cast<std::ptrdiff_t>(length));
    }
} // namespace

void ThumbnailLibrary::Init(UiRenderer &ui, Platform &platform, Emulator &emulator, const AppSettings &settings)
{
    m_ui = &ui;
    m_platform = &platform;
    m_emulator = &emulator;
    m_settings = &settings;
    m_boxArt = settings.downloadBoxArt; // controls remote downloads only; local covers always appear
    m_sortMode = static_cast<SortMode>(std::clamp(settings.librarySortMode, 0,
                              static_cast<int>(SortMode::Count) - 1));
    // Existing settings may have saved the old Recent sort option.
    // That view now has its own sidebar tab, so Library starts in A-Z.
    if (m_sortMode == SortMode::Recent)
        m_sortMode = SortMode::Az;
    m_onlyPacks = settings.libraryOnlyPacks;
    LoadRecent();
    LoadArchive();
    // Re-read manual artwork each launch (so replacing a PNG takes effect).
    // Keep only remote covers from this square-format version; neither old
    // widescreen remote art nor previously cached local covers are trusted.
    for (auto it = m_saved.begin(); it != m_saved.end();)
        it = it->first.compare(0, std::strlen(kBoxPrefix), kBoxPrefix) == 0 &&
                     it->second.key != kRemoteKey
                 ? m_saved.erase(it)
                 : std::next(it);
    LoadMetadata();
    Rescan();
}

const char *ThumbnailLibrary::TagLabel(Tag tag)
{
    switch (tag)
    {
    case Tag::Official: return "Official";
    case Tag::Unreleased: return "Unreleased";
    case Tag::Homebrew: return "Homebrew";
    default: return "Unassigned";
    }
}

const char *ThumbnailLibrary::SortLabel(SortMode mode)
{
    switch (mode)
    {
    case SortMode::Recent: return "Recent";
    case SortMode::Official: return "Official";
    case SortMode::Unreleased: return "Unreleased";
    case SortMode::Homebrew: return "Homebrew";
    case SortMode::Score: return "Score";
    default: return "A-Z";
    }
}

void ThumbnailLibrary::LoadRecent()
{
    m_recent.clear();
    {
        const std::vector<uint8_t> bytes = m_platform->ReadRomsFile(kRecentName, true);
        const std::string text(bytes.begin(), bytes.end());
        for (size_t start = 0; start < text.size();)
        {
            size_t end = text.find('\n', start);
            if (end == std::string::npos)
                end = text.size();
            std::string line = text.substr(start, end - start);
            start = end + 1;
            while (!line.empty() && line.back() == '\r')
                line.pop_back();
            if (!line.empty())
                m_recent.push_back(line);
        }
    }
    if (m_recent.size() > 200) m_recent.resize(200);
}

void ThumbnailLibrary::LoadMetadata()
{
    m_metadataDirty = false;
    m_metadata.clear();
    const auto bytes = m_platform->ReadRomsFile("BoxArt/metadata.tsv", false);
    // An existing file we could not read is not a blank metadata table.
    m_metadataReadFailed = bytes.empty() && m_platform->RomsFileExists("BoxArt/metadata.tsv", false);
    if (m_metadataReadFailed) std::fprintf(stderr, "[Library] Metadata file is empty or unreadable; refusing to overwrite it.\n");
    const std::string content(bytes.begin(), bytes.end());
    for (size_t begin = 0; begin < content.size();)
    {
        size_t end = content.find('\n', begin);
        if (end == std::string::npos) end = content.size();
        std::string row = content.substr(begin, end - begin);
        begin = end + 1;
        if (!row.empty() && row.back() == '\r') row.pop_back();
        if (row.empty() || row[0] == '#') continue;
        const size_t a = row.find('\t');
        const size_t b = a == std::string::npos ? a : row.find('\t', a + 1);
        if (a == std::string::npos || b == std::string::npos || a == 0) continue;
        const std::string name = row.substr(0, a), label = row.substr(a + 1, b - a - 1);
        // Only content identities are supported. Never overwrite an old or
        // otherwise unrecognized file; conversion is deliberately external.
        if (name.compare(0, 3, "id:") != 0)
        {
            m_metadataReadFailed = true;
            continue;
        }
        Metadata meta;
        if (label == "Official") meta.tag = Tag::Official;
        else if (label == "Unreleased") meta.tag = Tag::Unreleased;
        else if (label == "Homebrew") meta.tag = Tag::Homebrew;
        // Blank legacy categories have no explicit classification. Persist
        // deliberate clearing as Unassigned so defaults cannot reappear.
        meta.hasTagOverride = meta.tag != Tag::None || label == "Unassigned";
        // Isolate the score so a blank rating on a favorite remains unrated.
        const size_t c = row.find('\t', b + 1);
        const std::string scoreText = row.substr(b + 1, c == std::string::npos ? c : c - b - 1);
        int score = -1;
        if (std::sscanf(scoreText.c_str(), "%d", &score) == 1 && score >= 0 && score <= 100)
            meta.score = score;
        if (c != std::string::npos)
            meta.favorite = row.substr(c + 1) == "favorite";
        m_metadata[name] = meta;
    }
}

bool ThumbnailLibrary::SaveMetadata()
{
    if (m_metadataReadFailed)
    {
        m_metadataDirty = true;
        return false;
    }
    std::vector<std::string> names;
    for (const auto &item : m_metadata) names.push_back(item.first);
    std::sort(names.begin(), names.end());
    std::string text = "# VBoy Color portable library metadata v3: id:CRC32-size, tag, score (0..100 or blank), favorite\n";
    for (const std::string &name : names)
    {
        const Metadata &m = m_metadata.at(name);
        if (!m.hasTagOverride && m.score < 0 && !m.favorite) continue;
        const char *tag = m.hasTagOverride ? TagLabel(m.tag) : "";
        text += name + "\t" + tag + "\t";
        if (m.score >= 0) text += std::to_string(m.score);
        text += "\t";
        if (m.favorite) text += "favorite";
        text += "\n";
    }
    m_metadataDirty = !m_platform->WriteRomsFile("BoxArt/metadata.tsv", false, text.data(), text.size());
    if (m_metadataDirty) std::fprintf(stderr, "[Library] Could not save BoxArt/metadata.tsv; changes remain in memory.\n");
    return !m_metadataDirty;
}

void ThumbnailLibrary::ApplyMetadataIdentity(Game &game, const std::string &id)
{
    game.identityChecked = true;
    game.metadataId = id;
    Metadata meta;
    if (const auto found = m_metadata.find(id); found != m_metadata.end()) meta = found->second;
    // Identity checks only change this entry; already identified copies
    // have the same stored metadata, and explicit edits update all copies.
    const Tag tag = meta.hasTagOverride ? meta.tag : game.defaultTag;
    if (game.tag != tag || game.score != meta.score || game.favorite != meta.favorite)
        m_resort = true;
    game.tag = tag;
    game.score = meta.score;
    game.favorite = meta.favorite;
}

void ThumbnailLibrary::EnsureMetadataIdentity(const std::string &name)
{
    Game *game = Find(name);
    if (!game || !game->metadataId.empty()) return;
    // Only an explicit edit may need to read a ROM synchronously before
    // the one-at-a-time background scan reaches it. Never on each frame.
    const auto rom = m_platform->ReadRomFile(game->rom.fullPath);
    if (!rom.empty())
        ApplyMetadataIdentity(*game, RomIdentity(TileColorPack::Crc32(rom.data(), rom.size()), rom.size()));
}

void ThumbnailLibrary::SetMetadata(const std::string &name, Tag tag, int score, bool favorite, bool categoryChanged)
{
    if (name.empty()) return;
    EnsureMetadataIdentity(name);
    Game *game = Find(name);
    if (!game || game->metadataId.empty()) return; // do not create filename-based metadata
    const std::string key = game->metadataId;
    score = std::clamp(score, -1, 100);
    Metadata &meta = m_metadata[key];
    if (categoryChanged)
    {
        meta.tag = tag;
        meta.hasTagOverride = true;
    }
    meta.score = score;
    meta.favorite = favorite;
    // Identical ROM dumps deliberately share explicit metadata, regardless of name.
    for (Game &entry : m_games)
        if (entry.metadataId == key)
        {
            entry.tag = meta.hasTagOverride ? meta.tag : entry.defaultTag;
            entry.score = score;
            entry.favorite = favorite;
        }
    SaveMetadata();
    Sort();
}

void ThumbnailLibrary::SetSearch(const std::string &query)
{
    const auto first=query.find_first_not_of(" \t\r\n");
    const std::string trimmed=first==std::string::npos ? "" : query.substr(first,query.find_last_not_of(" \t\r\n")-first+1);
    if (m_search==trimmed) return;
    m_search=trimmed;
    Sort();
}

void ThumbnailLibrary::Sort()
{
    const auto needle=FoldSearch(m_search);
    for (Game &game : m_games)
        game.searchMatches=m_recentView || needle.empty() || game.searchName.find(needle)!=std::string::npos;
    // Build ranks once per sort instead of searching history in each comparison.
    std::unordered_map<std::string, int> recentRanks;
    if (m_recentView || m_sortMode == SortMode::Recent)
        for (size_t i = 0; i < m_recent.size(); ++i)
            recentRanks.emplace(m_recent[i], static_cast<int>(i));
    auto recentRank = [this, &recentRanks](const std::string &name)
    {
        const auto it = recentRanks.find(name);
        return it == recentRanks.end() ? static_cast<int>(m_recent.size()) : it->second;
    };
    // (with only the games with a pack, the others go last - not shown)
    auto hidden = [this, &recentRank](const Game &game)
    {
        // A standalone Recently played tab lists ONLY historical entries.
        // The Library's own color-pack filter does not hide them here.
        if (m_recentView)
            return recentRank(game.rom.name) >= static_cast<int>(m_recent.size());
        return !game.searchMatches || (m_onlyPacks && !game.hasPack);
    };
    std::stable_sort(m_games.begin(), m_games.end(), [&](const Game &a, const Game &b)
                     {
                         if (hidden(a) != hidden(b))
                             return !hidden(a);
                         if (m_recentView || m_sortMode == SortMode::Recent)
                         {
                             const int ra = recentRank(a.rom.name), rb = recentRank(b.rom.name);
                             if (ra != rb) return ra < rb;
                             return a.order < b.order; // Recents ignores all Library priorities.
                         }
                         if (m_sortMode == SortMode::Az && a.favorite != b.favorite)
                             return a.favorite;
                         if (m_sortMode == SortMode::Official || m_sortMode == SortMode::Unreleased ||
                             m_sortMode == SortMode::Homebrew)
                         {
                             const Tag category = m_sortMode == SortMode::Official ? Tag::Official
                                   : m_sortMode == SortMode::Unreleased ? Tag::Unreleased : Tag::Homebrew;
                             if ((a.tag == category) != (b.tag == category)) return a.tag == category;
                             // Favorites only lead within the requested category, never among outsiders.
                             if (a.tag == category && b.tag == category && a.favorite != b.favorite)
                                 return a.favorite;
                         }
                         if (m_sortMode == SortMode::Score)
                         {
                             if ((a.score >= 0) != (b.score >= 0)) return a.score >= 0;
                             if (a.score != b.score) return a.score > b.score;
                         }
                         return a.order < b.order;
                     });
    m_shownCount = static_cast<size_t>(std::count_if(m_games.begin(), m_games.end(),
                                                     [&](const Game &game) { return !hidden(game); }));
    if (m_recentView) m_shownCount = std::min<size_t>(10, m_shownCount);
    m_resort = false;
    ++m_version;
}

void ThumbnailLibrary::SetOnlyPacks(bool onlyPacks)
{
    if (m_onlyPacks == onlyPacks)
        return;
    m_onlyPacks = onlyPacks;
    m_packQueue.clear();
    for (const Game &game : m_games)
        if (!game.identityChecked || (onlyPacks && !game.packChecked))
            m_packQueue.push_back(game.rom.name);
    Sort();
}

void ThumbnailLibrary::SetHasPack(Game &game, bool hasPack)
{
    game.packChecked = true;
    if (game.hasPack != hasPack)
    {
        game.hasPack = hasPack;
        if (m_onlyPacks && !m_recentView)
            m_resort = true;
    }
    // Known next time too (the file keeps it with the game's pictures).
    for (const std::string &key : {game.rom.name, kBoxPrefix + game.rom.name})
        if (const auto saved = m_saved.find(key); saved != m_saved.end() && saved->second.hasPack != hasPack)
        {
            saved->second.hasPack = hasPack;
            m_archiveDirty = true;
        }
}

void ThumbnailLibrary::CheckPackNext()
{
    while (!m_packQueue.empty())
    {
        const std::string name = m_packQueue.front();
        m_packQueue.pop_front();
        Game *game = Find(name);
        if (!game || (game->identityChecked && game->packChecked))
            continue;
        m_checkIsPack = true;
        m_check = std::async(std::launch::async,
                             [platform = m_platform, name, path = game->rom.fullPath]()
                             {
                                 Checked checked;
                                 checked.name = name;
                                 checked.packOnly = true;
                                 const std::vector<uint8_t> rom = platform->ReadRomFile(path);
                                 if (rom.empty())
                                     return checked;
                                 checked.read = true;
                                 const uint32_t crc = TileColorPack::Crc32(rom.data(), rom.size());
                                 checked.identity = RomIdentity(crc, rom.size());
                                 checked.hasPack =
                                     !Emulator::FindPackBytes(*platform, name, crc, static_cast<uint32_t>(rom.size())).empty();
                                 return checked;
                             });
        return; // (one at a time)
    }
}

void ThumbnailLibrary::SetRecentView(bool enabled)
{
    if (m_recentView == enabled)
        return;
    m_recentView = enabled;
    Sort(); // Reuses the same cached thumbnails; no new allocation or fetch.
}

void ThumbnailLibrary::SetSortMode(SortMode mode)
{
    if (mode < SortMode::Az || mode >= SortMode::Count || m_sortMode == mode)
        return;
    m_sortMode = mode;
    Sort();
}

void ThumbnailLibrary::NotePlayed(const std::string &name)
{
    m_recent.erase(std::remove(m_recent.begin(), m_recent.end(), name), m_recent.end());
    m_recent.insert(m_recent.begin(), name);
    if (m_recent.size() > 200)
        m_recent.resize(200);
    std::string text;
    for (const std::string &line : m_recent)
        text += line + "\n";
    m_platform->WriteRomsFile(kRecentName, true, text.data(), text.size());
    if (m_recentView || m_sortMode == SortMode::Recent)
        Sort();
}

ThumbnailLibrary::Game *ThumbnailLibrary::Find(const std::string &name)
{
    for (Game &game : m_games)
        if (game.rom.name == name)
            return &game;
    return nullptr;
}

int ThumbnailLibrary::IndexOf(const std::string &name) const
{
    for (size_t i = 0; i < m_shownCount; ++i)
        if (m_games[i].rom.name == name)
            return static_cast<int>(i);
    return -1;
}

bool ThumbnailLibrary::PrepareFolderChange()
{
    if (m_metadataDirty && !SaveMetadata()) return false;
    // Wait only during an explicit folder change, before paths are changed.
    // Never block the render loop on an in-flight archive during normal use.
    if (m_saving.valid() && !m_saving.get()) m_archiveDirty = true;
    if (m_archiveDirty)
    {
        SaveArchive();
        if (m_saving.valid() && !m_saving.get())
        {
            m_archiveDirty = true;
            std::fprintf(stderr, "[Library] Could not flush thumbnail archive before folder change.\n");
            return false;
        }
    }
    if (m_check.valid()) FinishCheck(m_check.get());
    if (m_card.valid()) FinishCard();
    // Resume queued work if the folder chooser is cancelled or fails.
    if (m_toMake) Recheck(m_toMake->name);
    m_toMake.reset();
    const std::string making = m_making;
    m_emulator->StopThumbnails();
    m_making.clear();
    if (!making.empty()) Recheck(making);
    std::string name;
    std::vector<uint8_t> rgb;
    while (m_emulator->TakeThumbnail(name, rgb)) {}
    // FinishCheck/FinishCard can dirty the archive after the first flush.
    if (m_archiveDirty)
    {
        SaveArchive();
        if (m_saving.valid() && !m_saving.get())
        {
            m_archiveDirty = true;
            return false;
        }
    }
    return true;
}

void ThumbnailLibrary::ReloadFolders(bool gamesChanged)
{
    // Invalidate old-folder artwork and ROM checks even when a new ROM
    // has the same filename. Reuse texture handles, not old contents.
    if (m_check.valid()) { m_check.wait(); (void)m_check.get(); }
    if (m_card.valid()) { m_card.wait(); (void)m_card.get(); }
    if (m_saving.valid()) { m_saving.wait(); (void)m_saving.get(); }
    m_toMake.reset();
    m_emulator->StopThumbnails();
    m_making.clear();
    std::string name;
    std::vector<uint8_t> rgb;
    while (m_emulator->TakeThumbnail(name, rgb)) {}
    m_discardDownload = !m_downloading.empty();
    for (const Game &game : m_games)
        if (game.texture.IsValid()) m_spareTextures.push_back(game.texture);
    m_games.clear();
    m_shownCount = 0;
    m_saved.clear();
    m_archiveDirty = false;
    m_framesSinceSave = 0;
    m_archiveRetryDelay = 0;
    m_downloadsUnavailable = false;
    LoadRecent();
    LoadArchive();
    for (auto it = m_saved.begin(); it != m_saved.end();)
        it = it->first.compare(0, std::strlen(kBoxPrefix), kBoxPrefix) == 0 &&
                     it->second.key != kRemoteKey ? m_saved.erase(it) : std::next(it);
    if (gamesChanged) LoadMetadata();
    Rescan();
}

void ThumbnailLibrary::Rescan()
{
    std::vector<Game> previous = std::move(m_games);
    m_games.clear();
    m_decodeQueue.clear();
    m_checkQueue.clear();
    m_localBoxPaths.clear();
    m_noBoxArt.clear();
    m_coverScanExhausted = false;
    m_waitingForCover = false;
    // Even without a folder, run cleanup and reset the shown count below.
    const bool hasFolder = m_platform->HasRomsFolder();
    const auto roms = hasFolder ? m_platform->ScanRoms() : decltype(m_platform->ScanRoms()){};
    for (const RomEntry &rom : roms)
    {
        Game game;
        game.rom = rom;
        game.searchName = FoldSearch(rom.name);
        game.defaultTag = game.tag = DefaultCategory(rom.name);
        game.order = static_cast<int>(m_games.size());
        SplitName(rom.name, game.title, game.details);
        for (const char *extension : {".png", ".jpg", ".jpeg"})
        {
            const std::string file = "BoxArt/" + rom.name + extension;
            if (m_platform->RomsFileExists(file, false))
            {
                m_localBoxPaths[rom.name] = file;
                break;
            }
        }
        // Keep what's already showing (and its texture) for games still here.
        for (Game &old : previous)
            if (old.rom.name == rom.name)
            {
                game.hasPack = old.hasPack;
                game.packChecked = old.packChecked;
                game.ready = old.ready;
                game.failed = old.failed;
                game.showingBox = old.showingBox;
                game.texture = old.texture;
                old.texture = UiImageHandle{};
                break;
            }
        // New here: whether it has a pack, as last known.
        if (!game.packChecked)
            for (const std::string &key : {rom.name, kBoxPrefix + rom.name})
                if (const auto saved = m_saved.find(key); saved != m_saved.end())
                {
                    game.hasPack = saved->second.hasPack;
                    break;
                }
        m_games.push_back(std::move(game));
    }
    m_packQueue.clear();
    for (const Game &game : m_games)
    {
        m_decodeQueue.push_back(game.rom.name);
        m_checkQueue.push_back(game.rom.name);
        // Always identify ROMs, even when they have manual covers or the
        // color-pack filter is off. Re-read on rescan to detect replacement.
        m_packQueue.push_back(game.rom.name);
    }
    Sort();
    // Recycle GPU textures rather than allocating a new streaming image
    // every time the Games folder is changed. These form a bounded pool:
    // the largest number of cards displayed during this app session.
    for (Game &old : previous)
        if (old.texture.IsValid())
            m_spareTextures.push_back(old.texture);

    if (!hasFolder) return; // no folder to write to; keep cached archive for now

    // Do not indefinitely retain CPU-side JPEG/PNG cache entries for games
    // no longer in the selected Games folder. This runs only on a rescan,
    // not every frame, and does not touch any manual BoxArt file or metadata.
    for (auto it = m_saved.begin(); it != m_saved.end();)
    {
        const std::string &key = it->first;
        const std::string name =
            key.compare(0, std::strlen(kBoxPrefix), kBoxPrefix) == 0
                ? key.substr(std::strlen(kBoxPrefix)) : key;
        const bool belongsToGame = std::any_of(m_games.begin(), m_games.end(),
                                              [&name](const Game &game) { return game.rom.name == name; });
        if (!belongsToGame)
        {
            it = m_saved.erase(it);
            m_archiveDirty = true;
        }
        else
            ++it;
    }
}

void ThumbnailLibrary::Recheck(const std::string &name)
{
    if (name.empty() || name == m_making)
        return;
    m_checkQueue.erase(std::remove(m_checkQueue.begin(), m_checkQueue.end(), name), m_checkQueue.end());
    m_checkQueue.push_front(name);
    m_waitingForCover = false;
}

void ThumbnailLibrary::RebuildAll()
{
    m_waitingForCover = false;
    // Preserve BOTH manual and downloaded cover entries. Rebuild ONLY
    // generated title-screen fallbacks, without touching BoxArt files.
    for (auto it = m_saved.begin(); it != m_saved.end();)
        it = it->first.compare(0, std::strlen(kBoxPrefix), kBoxPrefix) == 0 ? std::next(it) : m_saved.erase(it);
    m_decodeQueue.clear();
    m_checkQueue.clear();
    for (const Game &game : m_games)
        m_checkQueue.push_back(game.rom.name);
    m_archiveDirty = true;
}

void ThumbnailLibrary::SetBoxArt(bool boxArt)
{
    // The switch ONLY governs remote downloads. Manual BoxArt files never
    // disappear, regardless of this setting.
    if (m_boxArt == boxArt)
        return;
    m_boxArt = boxArt;
    m_waitingForCover = false;
    m_noBoxArt.clear();
    m_coverScanExhausted = false;
    m_downloadsUnavailable = false; // retry if enabled after a past failure
    for (Game &game : m_games)
    {
        if (m_localBoxPaths.count(game.rom.name))
            continue; // manual art unaffected
        game.ready = false; // ensure a remote/fallback transition reuploads
        m_decodeQueue.push_back(game.rom.name);
        // When downloads are OFF, schedule missing title-screen fallbacks.
        if (!boxArt && game.rom.name != m_making &&
            std::find(m_checkQueue.begin(), m_checkQueue.end(), game.rom.name) == m_checkQueue.end())
            m_checkQueue.push_back(game.rom.name);
    }
}

bool ThumbnailLibrary::WantsBoxArt(const std::string &name) const
{
    if (std::find(m_noBoxArt.begin(), m_noBoxArt.end(), name) != m_noBoxArt.end())
        return false;
    if (m_localBoxPaths.count(name))
        return true; // local always, including while remote downloads are OFF
    return m_boxArt && !m_downloadsUnavailable;
}

bool ThumbnailLibrary::WaitingForBoxArt(const std::string &name) const
{
    if (!WantsBoxArt(name))
        return false;
    const auto art = m_saved.find(kBoxPrefix + name);
    if (art == m_saved.end())
        return true;
    // A downloaded entry is NOT a substitute for a newly supplied
    // manual file, and an old local entry must not hide remote fallback.
    return art->second.key !=
           (m_localBoxPaths.count(name) ? kLocalKey : kRemoteKey);
}

bool ThumbnailLibrary::BoxArtToCome() const
{
    if (Downloading())
        return true;
    // The next scan was already exhausted; avoid a redundant full-list
    // traversal from the thumbnail autosave check every render frame.
    if (m_coverScanExhausted)
        return false;
    for (const Game &game : m_games)
        if (WaitingForBoxArt(game.rom.name))
            return true;
    return false;
}

int ThumbnailLibrary::Remaining() const
{
    int remaining = (m_making.empty() ? 0 : 1) + (m_toMake ? 1 : 0) + (m_check.valid() && !m_checkIsPack ? 1 : 0);
    for (const std::string &name : m_checkQueue)
        if (!WaitingForBoxArt(name))
            ++remaining;
    return remaining;
}

const ThumbnailLibrary::Saved *ThumbnailLibrary::ShownFor(const std::string &name, bool &box) const
{
    const auto art = m_saved.find(kBoxPrefix + name);
    if (art != m_saved.end())
    {
        // Priority: manual BoxArt > optional downloaded cover > title shot.
        // Never show cached remote art when a local cover exists, even
        // while that local PNG/JPG is being read in the background.
        const bool manual = m_localBoxPaths.count(name) != 0;
        if ((manual && art->second.key == kLocalKey) ||
            (!manual && m_boxArt && art->second.key == kRemoteKey))
        {
            box = true;
            return &art->second;
        }
    }
    box = false;
    const auto title = m_saved.find(name);
    return title == m_saved.end() || title->second.key.compare(0,3,"f3 ") != 0 ? nullptr : &title->second;
}

namespace
{
    std::vector<uint8_t> MakeBoxArtCard(const std::vector<uint8_t> &bytes, uint32_t width, uint32_t height);
}

void ThumbnailLibrary::DownloadNext()
{
    if (m_card.valid() || !m_downloading.empty())
        return;

    // First process any missing LOCAL covers (before any network request).
    for (const Game &game : m_games)
    {
        const auto file = m_localBoxPaths.find(game.rom.name);
        if (file == m_localBoxPaths.end() || !WaitingForBoxArt(game.rom.name))
            continue;
        m_card = std::async(std::launch::async,
                            [name = game.rom.name, path = file->second, platform = m_platform]()
                            {
                                const auto bytes = platform->ReadRomsFile(path, false);
                                return Card{name, MakeBoxArtCard(bytes, kWidth, kHeight), true};
                            });
        return;
    }

    // Optional fallback download ONLY for games without manual artwork.
    if (m_boxArt && !m_downloadsUnavailable)
    {
        for (const Game &game : m_games)
        {
            if (m_localBoxPaths.count(game.rom.name) || !WaitingForBoxArt(game.rom.name))
                continue;
            if (!m_platform->StartDownload(BoxArtUrl(RemoteCoverStem(game.rom.name))))
            {
                m_downloadsUnavailable = true;
                m_waitingForCover = false;
                break;
            }
            m_downloading = game.rom.name;
            return;
        }
    }
    // No local image to decode or eligible network cover to fetch.
    // Nothing changes until the folder is rescanned or the toggle changes.
    m_coverScanExhausted = true;
}

namespace
{
    // (On a thread of its own - nothing here touches the library.)
    std::vector<uint8_t> MakeBoxArtCard(const std::vector<uint8_t> &bytes, uint32_t width, uint32_t height)
    {
        int w = 0, h = 0, channels = 0;
        stbi_uc *pixels = bytes.empty() ? nullptr
                                        : stbi_load_from_memory(bytes.data(), static_cast<int>(bytes.size()), &w, &h, &channels, 3);
        if (!pixels || w < 8 || h < 8)
        {
            if (pixels)
                stbi_image_free(pixels);
            return {};
        }
        const std::vector<uint8_t> card = ComposeBoxArt(pixels, w, h, width, height);
        stbi_image_free(pixels);
        return EncodePng(card, width, height);
    }
} // namespace

void ThumbnailLibrary::FinishCard()
{
    Card card = m_card.get();
    m_waitingForCover = false;
    // A new manual cover must win even if a remote download was in flight.
    if (!Find(card.name) || (!card.manual && m_localBoxPaths.count(card.name)))
        return;
    if (card.png.empty())
    {
        // None to get (or no internet): its title screen it is - in its turn
        // (it's still waiting in the queue, unless something took it out).
        m_noBoxArt.push_back(card.name);
        if (card.name != m_making &&
            std::find(m_checkQueue.begin(), m_checkQueue.end(), card.name) == m_checkQueue.end())
            m_checkQueue.push_back(card.name);
        return;
    }
    Saved saved;
    saved.key = card.manual ? kLocalKey : kRemoteKey;
    saved.png = std::move(card.png);
    m_saved[kBoxPrefix + card.name] = std::move(saved);
    m_archiveDirty = true;
    // A box may already be showing; its 'showingBox' bit alone cannot
    // distinguish downloaded from manual art, so force a fresh upload.
    if (Game *game = Find(card.name))
        game->ready = false;
    m_decodeQueue.push_back(card.name); // (shown once the menu's open)
}

void ThumbnailLibrary::Update(bool allowed)
{
    m_emulator->SetThumbnailsAllowed(allowed);

    // A game started (from the library, a dropped file, ...): it's the most recent.
    if (m_emulator->RomName() != m_lastPlayed)
    {
        m_lastPlayed = m_emulator->RomName();
        if (!m_lastPlayed.empty())
            NotePlayed(m_lastPlayed);
    }

    // A finished one: show it, file it.
    std::string name;
    std::vector<uint8_t> rgb;
    while (m_emulator->TakeThumbnail(name, rgb))
    {
        Game *game = Find(name);
        const bool wasMaking = name == m_making;
        if (wasMaking)
            m_making.clear();
        if (!game || !wasMaking) continue; // stale or removed worker result
        if (rgb.size() != static_cast<size_t>(Emulator::kPreviewWidth) * Emulator::kPreviewHeight * 3)
        {
            if (game)
                game->failed = !game->ready;
            continue;
        }
        Saved saved;
        saved.key = wasMaking ? m_makingKey : std::string();
        saved.hasPack = wasMaking && m_makingHasPack;
        const auto square = ComposeGeneratedCard(rgb.data(), Emulator::kPreviewWidth, Emulator::kPreviewHeight, kWidth, kHeight);
        saved.png = EncodePng(square, kWidth, kHeight);
        m_saved[name] = std::move(saved);
        m_archiveDirty = true;
        if (game)
        {
            if (wasMaking)
                SetHasPack(*game, m_makingHasPack);
            bool box = false;
            ShownFor(name, box);
            if (!box) // (its box art stays)
                Upload(*game, square, false);
        }
    }

    // Saved ones, a couple a frame - while the menu's open (uploading one
    // waits for the GPU, which a game being played shouldn't).
    for (int decoded = 0; allowed && decoded < kDecodesPerFrame && !m_decodeQueue.empty();)
    {
        const std::string next = m_decodeQueue.front();
        m_decodeQueue.pop_front();
        Game *game = Find(next);
        bool box = false;
        const Saved *saved = ShownFor(next, box);
        if (!game || !saved || (game->ready && game->showingBox == box))
            continue;
        if (const auto title = m_saved.find(next); title != m_saved.end() && !game->packChecked &&
                                                   game->hasPack != title->second.hasPack)
        {
            game->hasPack = title->second.hasPack; // (as last known)
            m_resort = m_resort || (m_onlyPacks && !m_recentView);
        }
        int w = 0, h = 0, channels = 0;
        stbi_uc *pixels = stbi_load_from_memory(saved->png.data(), static_cast<int>(saved->png.size()), &w, &h, &channels, 3);
        if (pixels && w == static_cast<int>(kWidth) && h == static_cast<int>(kHeight))
            Upload(*game, std::vector<uint8_t>(pixels, pixels + static_cast<size_t>(w) * h * 3), box);
        if (pixels)
            stbi_image_free(pixels);
        ++decoded;
    }

    // One local image conversion or optional remote cover at a time.
    if (m_card.valid())
    {
        if (m_card.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            FinishCard();
    }
    else if (!m_downloading.empty())
    {
        std::vector<uint8_t> bytes;
        const int state = m_platform->PollDownload(bytes);
        if (state != 0)
        {
            if (m_discardDownload)
            {
                m_discardDownload = false;
                m_downloading.clear();
                return; // result belonged to the previous folder
            }
            if (state != 1) bytes.clear();
            m_card = std::async(std::launch::async,
                                [name = m_downloading, bytes = std::move(bytes)]()
                                { return Card{name, MakeBoxArtCard(bytes, kWidth, kHeight), false}; });
            m_downloading.clear();
        }
    }
    else if (!m_coverScanExhausted)
        DownloadNext();

    // Checks (on a thread of their own): one finished, the next started - and
    // a title screen to make, given to the worker once it's free.
    if (m_check.valid() && m_check.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        FinishCheck(m_check.get());
    if (m_toMake && allowed && m_making.empty() && m_emulator->WantsThumbnailInput())
    {
        if (Find(m_toMake->name))
        {
            m_making = m_toMake->name;
            m_makingKey = m_toMake->key;
            m_makingHasPack = m_toMake->hasPack;
            m_emulator->GiveThumbnailInput(std::move(m_toMake->input));
        }
        m_toMake.reset();
    }
    if (allowed && !m_check.valid())
    {
        // Identity checks do not wait for cover downloads or thumbnail jobs.
        CheckPackNext();
        if (!m_check.valid() && !m_toMake && m_making.empty() && !m_checkQueue.empty() && !m_waitingForCover)
            CheckNext();
    }
    if (m_resort) // (a game's pack turned up or went: the shown games changed)
        Sort();

    // Kept: once everything's done, or now and then while making them - while
    // the menu's open (the file's big enough for a game to stutter).
    if (m_saving.valid() && m_saving.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
    {
        if (!m_saving.get())
        {
            m_archiveDirty = true;
            m_archiveRetryDelay = kSaveEveryFrames;
            std::fprintf(stderr, "[Library] Thumbnail archive write failed; will retry.\n");
        }
    }
    if (allowed && m_archiveRetryDelay > 0) --m_archiveRetryDelay;
    if (m_archiveDirty && m_framesSinceSave < kSaveEveryFrames) ++m_framesSinceSave;
    if (allowed && m_archiveRetryDelay == 0 && m_archiveDirty && (m_framesSinceSave >= kSaveEveryFrames || (!m_check.valid() && !m_toMake && m_making.empty() && m_checkQueue.empty() && !BoxArtToCome())))
        SaveArchive();
}

void ThumbnailLibrary::CheckNext()
{
    // The next game not waiting for its box art (its title screen's only
    // made if it turns out there's none).
    const auto next = std::find_if(m_checkQueue.begin(), m_checkQueue.end(),
                                   [this](const std::string &name) { return !WaitingForBoxArt(name); });
    if (next == m_checkQueue.end())
    {
        m_waitingForCover = true;
        return;
    }
    const std::string name = *next;
    m_checkQueue.erase(next);
    Game *game = Find(name);
    if (!game)
        return;

    // (the settings as they are now: the thread doesn't touch the live ones)
    m_checkIsPack = false;
    m_check = std::async(
        std::launch::async,
        [platform = m_platform, name, path = game->rom.fullPath, colors = *m_settings]() mutable
        {
            Checked checked;
            checked.name = name;
            Emulator::ThumbnailInput &input = checked.input;
            input.name = name;
            input.rom = platform->ReadRomFile(path);
            if (input.rom.empty())
                return checked;
            checked.read = true;
            const uint32_t crc = TileColorPack::Crc32(input.rom.data(), input.rom.size());
            const uint32_t size = static_cast<uint32_t>(input.rom.size());
            checked.identity = RomIdentity(crc, input.rom.size());
            const ThumbnailRecipe &recipe = ThumbnailRecipeFor(crc);
            input.pack = Emulator::FindPackBytes(*platform, name, crc, size);
            checked.hasPack = !input.pack.empty();

            // The colors it starts with: its own (saved for it in Settings), its
            // suggestion, or Auto - what LibraryPage applies when it loads.
            colors.ApplyGameColors(*platform, name, crc);
            input.shadePalette = colors.EffectiveShadePalette();
            input.pattern = colors.ScreenPattern();
            const XrColor4f tint = colors.ScreenTint();
            input.tint[0] = tint.r;
            input.tint[1] = tint.g;
            input.tint[2] = tint.b;

            char key[160];
            std::snprintf(key, sizeof(key), "f%d r%08x %u %u c%d %d %.3f %.3f %.3f p%zu %08x", kThumbnailFormat, crc,
                          recipe.lastPress, recipe.frame, input.shadePalette, input.pattern, input.tint[0],
                          input.tint[1], input.tint[2], input.pack.size(),
                          input.pack.empty() ? 0u : TileColorPack::Crc32(input.pack.data(), input.pack.size()));
            checked.key = key;
            return checked;
        });
}

void ThumbnailLibrary::FinishCheck(Checked checked)
{
    Game *game = Find(checked.name);
    if (!game) // (gone from the folder meanwhile)
        return;
    if (!checked.read)
    {
        if (checked.packOnly)
        {
            game->identityChecked = true;
            game->packChecked = true;
        } // (as last known)
        else
            game->failed = !game->ready;
        return;
    }
    if (!checked.identity.empty()) ApplyMetadataIdentity(*game, checked.identity);
    SetHasPack(*game, checked.hasPack);
    if (checked.packOnly || WantsBoxArt(checked.name)) // (and it has it): no title screen needed
        return;
    const auto saved = m_saved.find(checked.name);
    if (saved != m_saved.end() && saved->second.key == checked.key)
        return; // up to date
    m_toMake = std::move(checked);
}

void ThumbnailLibrary::Upload(Game &game, const std::vector<uint8_t> &rgb, bool box)
{
    if (!game.texture.IsValid() && !m_spareTextures.empty())
    {
        game.texture = m_spareTextures.back();
        m_spareTextures.pop_back();
    }
    if (!game.texture.IsValid())
        game.texture = m_ui->CreateStreamingImage(kWidth, kHeight, VK_FORMAT_B8G8R8A8_SRGB);
    std::vector<uint8_t> bgra(static_cast<size_t>(kWidth) * kHeight * 4);
    for (size_t i = 0, n = static_cast<size_t>(kWidth) * kHeight; i < n; ++i)
    {
        bgra[i * 4 + 0] = rgb[i * 3 + 2];
        bgra[i * 4 + 1] = rgb[i * 3 + 1];
        bgra[i * 4 + 2] = rgb[i * 3 + 0];
        bgra[i * 4 + 3] = 255;
    }
    m_ui->UpdateStreamingImage(game.texture, bgra.data(), bgra.size());
    game.ready = true;
    game.showingBox = box;
    game.failed = false;
}

void ThumbnailLibrary::LoadArchive()
{
    const std::vector<uint8_t> bytes = m_platform->ReadRomsFile(kArchiveName, true);
    if (bytes.size() < 12 || std::memcmp(bytes.data(), kArchiveMagic, 8) != 0)
        return;
    size_t at = 8;
    uint32_t count = 0;
    if (!ReadLe(bytes, at, 4, count))
        return;
    for (uint32_t i = 0; i < count; ++i)
    {
        std::string name;
        Saved saved;
        uint32_t flags = 0, pngSize = 0;
        if (!ReadString(bytes, at, name) || !ReadString(bytes, at, saved.key) || !ReadLe(bytes, at, 1, flags) ||
            !ReadLe(bytes, at, 4, pngSize) || at + pngSize > bytes.size())
            return;
        saved.hasPack = (flags & 1) != 0;
        saved.png.assign(bytes.begin() + static_cast<std::ptrdiff_t>(at), bytes.begin() + static_cast<std::ptrdiff_t>(at + pngSize));
        at += pngSize;
        m_saved[name] = std::move(saved);
    }
}

void ThumbnailLibrary::SaveArchive()
{
    if (m_saving.valid())
    {
        if (m_saving.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return; // (still writing the last one - next time)
        if (!m_saving.get()) m_archiveDirty = true;
    }
    std::vector<uint8_t> bytes(kArchiveMagic, kArchiveMagic + 8);
    AppendLe(bytes, static_cast<uint32_t>(m_saved.size()), 4);
    for (const auto &[name, saved] : m_saved)
    {
        AppendString(bytes, name);
        AppendString(bytes, saved.key);
        AppendLe(bytes, saved.hasPack ? 1u : 0u, 1);
        AppendLe(bytes, static_cast<uint32_t>(saved.png.size()), 4);
        bytes.insert(bytes.end(), saved.png.begin(), saved.png.end());
    }
    // (written on a thread of its own: a few MB through the system's folder
    // access would hold the menu up)
    m_saving = std::async(std::launch::async, [platform = m_platform, bytes = std::move(bytes)]()
                          { return platform->WriteRomsFile(kArchiveName, true, bytes.data(), bytes.size()); });
    m_archiveDirty = false;
    m_framesSinceSave = 0;
}
