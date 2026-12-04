#pragma once
#include "menu/MenuPage.h"

// About the emulator and its open-source credits. This fork intentionally
// does not check for or install upstream releases.
class AboutPage : public MenuPage
{
public:
    void Init(UiRenderer &ui, const UiMenuResources &resources) override;
    std::string Title() const override { return "About"; }
    std::string Subtitle() const override { return kVersion; }
    std::vector<MenuHint> Hints() const override;

private:
    std::string kVersion;
};
