#pragma once

#include "gfx/UiRenderer.h"
#include "gfx/generated_icons/UiIconAtlas.h"

#include <array>

class Platform;

// Supplemental icons use distinct IDs outside the generated atlas range.
inline constexpr UiIconId kIconSupportCup = static_cast<UiIconId>(static_cast<int>(UiIconId::Count) + 1);
inline constexpr UiIconId kIconVirtualBoyController = static_cast<UiIconId>(static_cast<int>(UiIconId::Count) + 2);
inline constexpr UiIconId kIconFavoriteStar = static_cast<UiIconId>(static_cast<int>(UiIconId::Count) + 3);
inline constexpr UiIconId kIconSearch = static_cast<UiIconId>(static_cast<int>(UiIconId::Count) + 4);

// Loads the scale-specific packed icon atlases built by
// tools/pack_icon_atlas.py and draws individual icons via one shared UV grid.
class UiIconSet
{
public:
    void Load(UiRenderer &ui, Platform &platform, float menuScale);
    void SetMenuScale(UiRenderer &ui, Platform &platform, float menuScale);

    void Draw(UiRenderer &ui, UiIconId id, float x, float y, float size, float alpha = 1.0f,
              const XrColor4f &tint = XrColor4f{1.0f, 1.0f, 1.0f, 1.0f}) const;

private:
    std::array<UiImageHandle, 6> m_atlases;
    size_t m_activeAtlas = 0;
    UiImageHandle m_customIcons;
    void LoadCustomIcons(UiRenderer &ui);

    void EnsureAtlasLoaded(UiRenderer &ui, Platform &platform, size_t index);
};
