#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

class Platform;
enum class CoreChoice { Default, Beetle, Shrooms };
CoreChoice ReadCoreChoice(Platform &platform, const std::string &game = {});
bool WriteCoreChoice(Platform &platform, CoreChoice choice, const std::string &game = {});
const char *CoreChoiceLabel(CoreChoice choice);
CoreChoice ResolveCoreChoice(Platform &platform, const std::string &game);

// Experimental Windows adapter. No upstream code is distributed here.
// Each call is serialized by Emulator's existing emulation mutex.
class ShroomsCore
{
public:
    ShroomsCore();
    ~ShroomsCore();
    bool Initialize();
    bool Available() const;
    static bool ValidRom(size_t size);
    bool Load(const std::vector<uint8_t> &rom);
    void Unload();
    void Reset();
    bool Run(uint32_t buttons);
    const uint8_t *Frame() const;
    const int16_t *Audio() const;
    size_t AudioFrames() const;
    uint8_t *Ram();
    size_t RamSize() const;
private:
    struct Impl;
    std::unique_ptr<Impl> m;
};
