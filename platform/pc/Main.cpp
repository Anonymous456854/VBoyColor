// PC entry point: runs the same OpenXrApp used on Android, streamed to the
// headset via whatever OpenXR runtime is currently registered (Virtual
// Desktop, SteamVR, Oculus Link, ...). No desktop window - see the
// Rework-branch session notes for why (VD/SteamVR both stream a runtime's
// compositor output directly; a mirror window is a later nice-to-have).
#include "app/OpenXrApp.h"
#include "desktop/DesktopGamepad.h"
#include "desktop/DesktopPlatform.h"
#include "io/Settings.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>

// Recovery runs without GLFW, OpenXR or a connected headset. Only the
// Quest hand-controller enable flag is changed: all gameplay mappings,
// colors, game-specific preferences, and controller mode remain intact.
int main(int argc, char **argv)
{
    // Unbuffered stdout/stderr so logs show up immediately even when
    // redirected to a file (buffered-until-exit output made earlier
    // debugging in this session confusing).
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    std::setvbuf(stderr, nullptr, _IONBF, 0);

    // Used by "Enable Quest Controllers (Emergency).cmd" in the Windows
    // package. Handle this BEFORE the app's VR/gamepad initialization so
    // the player can recover from a menu lockout with no headset attached.
    if (argc == 2 && std::strcmp(argv[1], "--enable-quest-controllers") == 0)
    {
        DesktopPlatform platform("settings-vr.dat");
        AppSettings settings;
        if (!settings.Load(platform))
        {
            // No VR file at all means the built-in defaults already enable
            // Quest controllers. A corrupt/unreadable existing file must
            // not be overwritten, or saved mappings might be lost.
            if (!platform.RomsFileExists(platform.SettingsFileName(), true))
            {
                std::puts("No VR settings file found. Quest controllers are ON by default.");
                return 0;
            }
            std::fprintf(stderr, "ERROR: Existing VR settings could not be read. No changes made.\n");
            return 1;
        }

        settings.vrHandControllersEnabled = true;
        settings.vrLaserPointerEnabled = true;
        settings.Save(platform);
        // Save() is best-effort. Read the VR-specific file back so the
        // recovery script never falsely reports success on write failure.
        AppSettings verified;
        if (!platform.RomsFileExists(platform.SettingsFileName(), true) ||
            !verified.Load(platform) || !verified.vrHandControllersEnabled || !verified.vrLaserPointerEnabled)
        {
            std::fprintf(stderr, "ERROR: Could not save Quest controller recovery.\n");
            return 1;
        }
        std::puts("SUCCESS: Quest hand controllers and menu pointers are enabled.");
        std::puts("All custom Virtual Boy button mappings are preserved.");
        std::puts("Start VBoyColorVR.exe normally to use the restored controllers.");
        return 0;
    }

    // Ignore stdin EOF (e.g. when launched from a script/IDE with redirected
    // stdin) instead of treating it as an immediate quit request - learned
    // the hard way debugging hello_xr earlier this session.
    static bool quitRequested = false;
    std::thread exitPollingThread([]
                                  {
        std::printf("Press Enter to quit...\n");
        int ch = std::getchar();
        if (ch != EOF) {
            quitRequested = true;
        } });
    exitPollingThread.detach();

    std::printf("VBoy Color VR starting...\n");

    // Gamepads (an Xbox pad and the like) - GLFW's joystick API, no window:
    // what the Quest app gets from Android's input events.
    // Keep GPA raw button numbering separate from its POV hat directions.
    glfwInitHint(GLFW_JOYSTICK_HAT_BUTTONS, GLFW_FALSE);
    const bool gamepads = glfwInit() == GLFW_TRUE;
    if (!gamepads)
        std::fprintf(stderr, "VBoy Color VR: no gamepad support (glfwInit failed)\n");

    // Its own settings file: the flat VBoyColor.exe uses the same States
    // folder, with keys where this app has Touch controller inputs.
    DesktopPlatform platform("settings-vr.dat");
    if (gamepads) // (and the text fields' Copy and Paste - see DesktopPlatform::getClipboard)
    {
        platform.getClipboard = []
        {
            const char *text = glfwGetClipboardString(nullptr);
            return std::string(text ? text : "");
        };
        platform.setClipboard = [](const std::string &text) { glfwSetClipboardString(nullptr, text.c_str()); };
    }
    OpenXrApp app;
    try
    {
        OpenXrApp::InitInfo info;
        info.platform = &platform;
        app.Initialize(info);
        std::printf("VBoy Color VR initialized OK\n");
    }
    catch (const std::exception &ex)
    {
        std::fprintf(stderr, "VBoy Color VR: init failed: %s\n", ex.what());
        DesktopPlatform::ShowFatalError(std::string("VBoy Color VR couldn't start: ") + ex.what() +
                                        "\n\nIt needs a PC VR runtime (Quest Link / Air Link, Virtual Desktop or SteamVR) "
                                        "running, and a headset connected.");
        return 1;
    }

    bool requestRestart = false;
    int exitCode = 0;
    while (!quitRequested && !platform.RestartRequested() && !platform.QuitRequested())
    {
        try
        {
            bool exitRenderLoop = false;
            app.PollEvents(exitRenderLoop, requestRestart);
            if (exitRenderLoop)
            {
                std::printf("VBoy Color VR: exitRenderLoop requested\n");
                break;
            }

            if (app.IsSessionRunning())
            {
                if (gamepads)
                {
                    glfwPollEvents(); // (pads plugged in or out)
                    SetVirtualBoyControllerMode(app.VirtualBoyControllerModeEnabled());
                    const DesktopGamepad pad = PollDesktopGamepads();
                    app.SetGamepadButtonState(pad.bits);
                    app.SetGamepadMenuButtonPressed(pad.menu);
                }
                app.RenderFrame();
            }
            else
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(250));
            }
        }
        catch (const std::exception &ex)
        {
            std::fprintf(stderr, "VBoy Color VR: render loop failed: %s\n", ex.what());
            exitCode = 1;
            break;
        }
    }

    app.Shutdown();
    if (gamepads)
        glfwTerminate();
    std::printf("VBoy Color VR exiting\n");
    if (platform.RestartRequested())
        platform.Relaunch(); // (an update - see Updater)
    return exitCode;
}
