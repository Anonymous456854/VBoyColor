#include "emu/ShroomsCore.h"
#include "emu/Emulator.h"
#include "io/Platform.h"
#include <algorithm>
#include <array>
#include <cstdlib>
#include <new>
#include <utility>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace
{
std::string PreferencePath(const std::string &game)
{
    return game.empty() ? "emulation-core.txt" : "BoxArt/" + game + ".core";
}
constexpr size_t kRam = 65536;
constexpr unsigned kWidth = 1024, kHeight = 448, kVisibleWidth = 768, kVisibleHeight = 224;
constexpr unsigned kSourceRate = 41700, kOutputRate = 44100, kAudioCapacity = 2048;
}
CoreChoice ReadCoreChoice(Platform &platform, const std::string &game)
{
    const auto bytes = platform.ReadRomsFile(PreferencePath(game), game.empty());
    const std::string text(bytes.begin(), bytes.end());
    if (text == "shrooms") return CoreChoice::Shrooms;
    if (text == "beetle") return CoreChoice::Beetle;
    return game.empty() ? CoreChoice::Beetle : CoreChoice::Default;
}
bool WriteCoreChoice(Platform &platform, CoreChoice choice, const std::string &game)
{
    const std::string value = choice == CoreChoice::Shrooms ? "shrooms" :
                              choice == CoreChoice::Beetle ? "beetle" : "default";
    return platform.WriteRomsFile(PreferencePath(game), game.empty(), value.data(), value.size());
}
const char *CoreChoiceLabel(CoreChoice choice)
{
    return choice == CoreChoice::Shrooms ? "Shrooms (experimental)" :
           choice == CoreChoice::Beetle ? "Beetle VB" : "Use global default";
}
CoreChoice ResolveCoreChoice(Platform &platform, const std::string &game)
{
    const CoreChoice own = ReadCoreChoice(platform, game);
    return own == CoreChoice::Default ? ReadCoreChoice(platform) : own;
}

// Opaque native simulation; the function signatures follow the upstream
// public C interface. No libretro symbols are overridden.
struct VB;
struct ShroomsCore::Impl
{
#ifdef _WIN32
    HMODULE library = nullptr;
#endif
    size_t (*sizeOf)() = nullptr;
    VB *(*init)(VB *) = nullptr;
    VB *(*reset)(VB *) = nullptr;
    int (*setRom)(VB *, void *, uint32_t) = nullptr;
    int (*setRam)(VB *, void *, uint32_t) = nullptr;
    uint16_t (*setKeys)(VB *, uint16_t) = nullptr;
    int (*emulate)(VB *, uint32_t *) = nullptr;
    void (*getPixels)(VB *, void *, int, int, void *, int, int) = nullptr;
    int (*setSamples)(VB *, void *, int, unsigned) = nullptr;
    void *(*getSamples)(VB *, int *, unsigned *, unsigned *) = nullptr;
    VB *state = nullptr;
    std::vector<uint8_t> rom;
    std::vector<uint8_t> ram;
    std::vector<uint8_t> frame;
    std::array<uint8_t, kVisibleWidth * kVisibleHeight> pixels{};
    std::array<int16_t, kAudioCapacity * 2> input{};
    std::array<int16_t, kAudioCapacity * 4> audio{};
    unsigned phase = 0;
    size_t audioFrames = 0;
    bool ready = false;
};

ShroomsCore::ShroomsCore() = default;
ShroomsCore::~ShroomsCore()
{
    Unload();
#ifdef _WIN32
    if (m && m->library) FreeLibrary(m->library);
#endif
}
bool ShroomsCore::Initialize()
{
    if (m) return m->ready;
#ifdef _WIN32
    // Only an explicitly installed DLL next to the executable. Never search
    // the current directory, ROM folders, PATH, or download code at runtime.
    std::wstring path(32768, L'\0');
    const DWORD len = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (!len || len >= path.size()) return false;
    path.resize(len);
    const auto slash = path.find_last_of(L"/\\");
    if (slash == std::wstring::npos) return false;
    path.resize(slash + 1);
    path += L"shrooms-vb-core.dll";
    auto p = std::make_unique<Impl>();
    p->library = LoadLibraryExW(path.c_str(), nullptr, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
    if (!p->library) return false;
#define BIND(member, symbol) p->member = reinterpret_cast<decltype(p->member)>(GetProcAddress(p->library, symbol))
    BIND(sizeOf, "vbSizeOf"); BIND(init, "vbInit"); BIND(reset, "vbReset");
    BIND(setRom, "vbSetCartROM"); BIND(setRam, "vbSetCartRAM"); BIND(setKeys, "vbSetKeys");
    BIND(emulate, "vbEmulate"); BIND(getPixels, "vbGetPixels");
    BIND(setSamples, "vbSetSamples"); BIND(getSamples, "vbGetSamples");
#undef BIND
    p->ready = p->sizeOf && p->init && p->reset && p->setRom && p->setRam && p->setKeys &&
               p->emulate && p->getPixels && p->setSamples && p->getSamples;
    if (!p->ready) { FreeLibrary(p->library); return false; }
    m = std::move(p);
    return true;
#else
    return false; // native Quest/Android not part of the initial experiment
#endif
}
bool ShroomsCore::Available() const { return m && m->ready; }
bool ShroomsCore::ValidRom(size_t size) { return size >= 16 && size <= 16u * 1024u * 1024u && !(size & (size - 1)); }
bool ShroomsCore::Load(const std::vector<uint8_t> &rom)
{
    if (!Available() || !ValidRom(rom.size())) return false;
    Unload();
    const size_t bytes = m->sizeOf();
    if (!bytes || bytes > 64u * 1024u * 1024u) return false;
    m->state = static_cast<VB *>(std::calloc(1, bytes));
    if (!m->state) return false;
    try
    {
        m->rom = rom; // upstream retains the caller's buffer
        m->ram.assign(kRam, 0);
        m->frame.assign(static_cast<size_t>(kWidth) * kHeight * 4, 0);
    }
    catch (const std::bad_alloc &)
    {
        Unload();
        return false;
    }
    if (!m->init(m->state) ||
        m->setRom(m->state, m->rom.data(), static_cast<uint32_t>(m->rom.size())) ||
        m->setRam(m->state, m->ram.data(), static_cast<uint32_t>(m->ram.size())))
    {
        Unload();
        return false;
    }
    Reset();
    return true;
}
void ShroomsCore::Unload()
{
    if (!m) return;
    std::free(m->state);
    m->state = nullptr;
    std::vector<uint8_t>().swap(m->rom);
    std::vector<uint8_t>().swap(m->ram);
    std::vector<uint8_t>().swap(m->frame);
    m->phase = 0;
    m->audioFrames = 0;
}
void ShroomsCore::Reset()
{
    if (!m || !m->state) return;
    m->reset(m->state);
    m->phase = 0;
    m->audioFrames = 0;
}
bool ShroomsCore::Run(uint32_t buttons)
{
    if (!m || !m->state) return false;
    using namespace VBButtonBit;
    struct Mapping { uint32_t frontend; uint16_t hardware; };
    constexpr Mapping map[] = {{A, 0x0004}, {B, 0x0008}, {R, 0x0010}, {L, 0x0020},
        {RightUp, 0x0040}, {RightRight, 0x0080}, {LeftRight, 0x0100}, {LeftLeft, 0x0200},
        {LeftDown, 0x0400}, {LeftUp, 0x0800}, {Start, 0x1000}, {Select, 0x2000},
        {RightLeft, 0x4000}, {RightDown, 0x8000}};
    uint16_t keys = 0x0002; // controller identification bit
    for (const auto &b : map) if (buttons & (1u << b.frontend)) keys |= b.hardware;
    m->setKeys(m->state, keys);
    // Native VSU stereo samples, then inexpensive rate conversion to the
    // existing 44.1 kHz audio pipeline. Preserve fractional phase across frames.
    if (m->setSamples(m->state, m->input.data(), 2, kAudioCapacity)) return false;
    uint32_t clocks = 397824; // 20 MHz / 50.27 Hz
    if (m->emulate(m->state, &clocks) || clocks) return false;
    unsigned count = 0;
    m->getSamples(m->state, nullptr, nullptr, &count);
    count = std::min(count, kAudioCapacity);
    m->audioFrames = 0;
    for (unsigned i = 0; i < count; ++i)
    {
        m->phase += kOutputRate;
        while (m->phase >= kSourceRate)
        {
            m->phase -= kSourceRate;
            const size_t pos = m->audioFrames++ * 2;
            m->audio[pos] = m->input[i * 2];
            m->audio[pos + 1] = m->input[i * 2 + 1];
        }
    }
    m->getPixels(m->state, m->pixels.data(), 1, kVisibleWidth,
                 m->pixels.data() + 384, 1, kVisibleWidth);
    // Preserve genuine left/right luminance; no invented Beetle shade tags.
    for (unsigned y = 0; y < kVisibleHeight; ++y)
        for (unsigned x = 0; x < kVisibleWidth; ++x)
        {
            const uint8_t value = m->pixels[y * kVisibleWidth + x];
            uint8_t *dst = m->frame.data() + (y * kWidth + x) * 4;
            dst[0] = dst[1] = dst[2] = value;
            dst[3] = 255;
        }
    return true;
}
const uint8_t *ShroomsCore::Frame() const { return m ? m->frame.data() : nullptr; }
const int16_t *ShroomsCore::Audio() const { return m ? m->audio.data() : nullptr; }
size_t ShroomsCore::AudioFrames() const { return m ? m->audioFrames : 0; }
uint8_t *ShroomsCore::Ram() { return m && m->state ? m->ram.data() : nullptr; }
size_t ShroomsCore::RamSize() const { return m && m->state ? m->ram.size() : 0; }
