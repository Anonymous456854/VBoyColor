// Gamepads on PC (DesktopGamepad.h), from two places at once:
//
// - GLFW's joystick API: every connected pad GLFW knows the layout of (Xbox
//   pads, DualShock/DualSense, Switch Pro, 8BitDo...), on any slot - not only
//   the first one, which a PC VR setup or a wheel/stick often takes.
// - On Windows also XInput itself, read directly: GLFW notices a pad plugged
//   in after the app started only when Windows announces a new HID device,
//   and Xbox pads (USB or the wireless adapter) often aren't HID devices - so
//   they went unseen until the app restarted. XInput sees them at once.
//
// A pad both report counts once (its buttons are OR'd together).
#include "desktop/DesktopGamepad.h"
#include "input/ButtonMapping.h"

#define GLFW_INCLUDE_NONE // (no OpenGL headers - only the joystick API)
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cctype>
#include <string>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <xinput.h>

#include <chrono>
#include <initializer_list>
#endif

namespace
{
    using namespace ButtonMapper;
    constexpr float kDeadzone = 0.5f;
    bool g_virtualBoyControllerMode = true;

    bool IsGpaControllerName(const char *rawName)
    {
        if (!rawName)
            return false;
        std::string name(rawName);
        std::transform(name.begin(), name.end(), name.begin(), [](unsigned char c)
                       { return static_cast<char>(std::tolower(c)); });
        return name.find("gamer-pro advanced") != std::string::npos ||
               name.find("gpa.") != std::string::npos ||
               name.find("gamer-pro") != std::string::npos ||
               name.find("bliss-box") != std::string::npos ||
               name.find("4-play/gp port") != std::string::npos;
    }


    void FromGlfw(DesktopGamepad &out)
    {
        for (int jid = GLFW_JOYSTICK_1; jid <= GLFW_JOYSTICK_LAST; ++jid)
        {
            // GPA adapters must use their physical Virtual Boy raw layout,
            // even when GLFW thinks they match a standard gamepad.
            GLFWgamepadstate pad{};
            if ((g_virtualBoyControllerMode && IsGpaControllerName(glfwGetJoystickName(jid))) ||
                !glfwJoystickIsGamepad(jid) || !glfwGetGamepadState(jid, &pad))
                continue;
            auto button = [&](int glfwButton, int emuButton)
            {
                if (pad.buttons[glfwButton] == GLFW_PRESS)
                    out.bits |= ButtonMapping[emuButton];
            };
            button(GLFW_GAMEPAD_BUTTON_A, EmuButton_A);
            button(GLFW_GAMEPAD_BUTTON_B, EmuButton_B);
            button(GLFW_GAMEPAD_BUTTON_X, EmuButton_X);
            button(GLFW_GAMEPAD_BUTTON_Y, EmuButton_Y);
            button(GLFW_GAMEPAD_BUTTON_LEFT_BUMPER, EmuButton_LShoulder);
            button(GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER, EmuButton_RShoulder);
            button(GLFW_GAMEPAD_BUTTON_BACK, EmuButton_Back);
            button(GLFW_GAMEPAD_BUTTON_START, EmuButton_Enter);
            button(GLFW_GAMEPAD_BUTTON_DPAD_UP, EmuButton_Up);
            button(GLFW_GAMEPAD_BUTTON_DPAD_DOWN, EmuButton_Down);
            button(GLFW_GAMEPAD_BUTTON_DPAD_LEFT, EmuButton_Left);
            button(GLFW_GAMEPAD_BUTTON_DPAD_RIGHT, EmuButton_Right);
            auto axis = [&](int glfwAxis, int negative, int positive)
            {
                if (pad.axes[glfwAxis] < -kDeadzone)
                    out.bits |= ButtonMapping[negative];
                if (pad.axes[glfwAxis] > kDeadzone)
                    out.bits |= ButtonMapping[positive];
            };
            axis(GLFW_GAMEPAD_AXIS_LEFT_X, EmuButton_LeftStickLeft, EmuButton_LeftStickRight);
            axis(GLFW_GAMEPAD_AXIS_LEFT_Y, EmuButton_LeftStickUp, EmuButton_LeftStickDown);
            axis(GLFW_GAMEPAD_AXIS_RIGHT_X, EmuButton_RightStickLeft, EmuButton_RightStickRight);
            axis(GLFW_GAMEPAD_AXIS_RIGHT_Y, EmuButton_RightStickUp, EmuButton_RightStickDown);
            // (triggers rest at -1: pressed from half way)
            if (pad.axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] > 0.0f)
                out.bits |= ButtonMapping[EmuButton_L2];
            if (pad.axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] > 0.0f)
                out.bits |= ButtonMapping[EmuButton_R2];
            if (pad.buttons[GLFW_GAMEPAD_BUTTON_GUIDE] == GLFW_PRESS ||
                (pad.buttons[GLFW_GAMEPAD_BUTTON_BACK] == GLFW_PRESS && pad.buttons[GLFW_GAMEPAD_BUTTON_START] == GLFW_PRESS))
                out.menu = true;
        }
    }


    // Generic DirectInput / USB controllers may appear as GLFW joysticks
    // without a standard gamepad mapping. The normal glfwGetGamepadState path
    // above ignores them; read their raw buttons, hats and axes instead.
    // Raw button numbering is device-specific, so this is a usable default,
    // not a substitute for a per-device GLFW mapping.
    void FromUnmappedGlfw(DesktopGamepad &out)
    {
        constexpr int rawButtonToEmu[] = {
            EmuButton_A, EmuButton_B, EmuButton_X, EmuButton_Y,
            EmuButton_LShoulder, EmuButton_RShoulder,
            EmuButton_Back, EmuButton_Enter,
            EmuButton_LThumb, EmuButton_RThumb,
            EmuButton_L2, EmuButton_R2,
            EmuButton_U1, EmuButton_U2, EmuButton_U3, EmuButton_U4
        };
        // Bliss-Box Gamer-Pro Advanced's HID layout for a real Virtual Boy pad.
        // Unlike an Xbox pad, Start/Select are HID buttons 6/5, L/R are 7/8,
        // and the second D-pad is delivered as buttons 9/4/3/10.
        // See Bliss-Box GPA manual and PCGamingWiki's Virtual Boy mapping.
        // Indexes here are zero-based GLFW button indexes.
        constexpr int gpaVirtualBoyToEmu[] = {
            // Gamer-Pro Advanced.2 reports physical B before physical A.
            EmuButton_B, EmuButton_A, EmuButton_RightStickLeft, EmuButton_RightStickDown,
            EmuButton_Back, EmuButton_Enter, EmuButton_LShoulder, EmuButton_RShoulder,
            EmuButton_RightStickUp, EmuButton_RightStickRight
        };
        constexpr int mappedButtonCount =
            static_cast<int>(sizeof(rawButtonToEmu) / sizeof(rawButtonToEmu[0]));
        constexpr int gpaButtonCount =
            static_cast<int>(sizeof(gpaVirtualBoyToEmu) / sizeof(gpaVirtualBoyToEmu[0]));
        // Many raw pads use axis 2/3 for triggers, resting at -1. Treating
        // those as a right stick would hold a direction forever and also
        // prevent the button-mapping screen from waiting for button release.
        static bool rightAxesChecked[GLFW_JOYSTICK_LAST + 1] = {};
        static bool hasCenteredRightAxes[GLFW_JOYSTICK_LAST + 1] = {};
        bool gpaDetected = false;

        for (int jid = GLFW_JOYSTICK_1; jid <= GLFW_JOYSTICK_LAST; ++jid)
        {
            const bool isBlissBox = IsGpaControllerName(glfwGetJoystickName(jid));
            if (!glfwJoystickPresent(jid) || (isBlissBox && !g_virtualBoyControllerMode) ||
                (!isBlissBox && glfwJoystickIsGamepad(jid)))
            {
                rightAxesChecked[jid] = false;
                continue; // standard controllers are already handled by FromGlfw
            }

            if (isBlissBox)
                gpaDetected = true;

            int buttonCount = 0;
            const unsigned char *buttons = glfwGetJoystickButtons(jid, &buttonCount);
            if (buttons)
            {
                const int *mapping = isBlissBox ? gpaVirtualBoyToEmu : rawButtonToEmu;
                const int count = isBlissBox ? gpaButtonCount : mappedButtonCount;
                for (int i = 0; i < buttonCount && i < count; ++i)
                    if (buttons[i] == GLFW_PRESS)
                        out.bits |= ButtonMapping[mapping[i]];
                // A real Virtual Boy has no Guide button: Select + Start.
                if (isBlissBox)
                {
                    if (buttonCount > 5 && buttons[4] == GLFW_PRESS && buttons[5] == GLFW_PRESS)
                        out.menu = true;
                }
                else if (buttonCount > 7 && buttons[6] == GLFW_PRESS && buttons[7] == GLFW_PRESS)
                    out.menu = true;
            }

            int hatCount = 0;
            const unsigned char *hats = glfwGetJoystickHats(jid, &hatCount);
            for (int i = 0; hats && i < hatCount; ++i)
            {
                if (hats[i] & GLFW_HAT_UP)
                    out.bits |= ButtonMapping[EmuButton_Up];
                if (hats[i] & GLFW_HAT_DOWN)
                    out.bits |= ButtonMapping[EmuButton_Down];
                if (hats[i] & GLFW_HAT_LEFT)
                    out.bits |= ButtonMapping[EmuButton_Left];
                if (hats[i] & GLFW_HAT_RIGHT)
                    out.bits |= ButtonMapping[EmuButton_Right];
            }

            int axisCount = 0;
            const float *axes = glfwGetJoystickAxes(jid, &axisCount);
            auto axis = [&](int idx, int negative, int positive)
            {
                if (!axes || idx >= axisCount)
                    return;
                if (axes[idx] < -kDeadzone)
                    out.bits |= ButtonMapping[negative];
                if (axes[idx] > kDeadzone)
                    out.bits |= ButtonMapping[positive];
            };
            // GPA's left D-pad can be exposed as either POV hat input or
            // axes 0/1. Both must produce the physical left D-pad directions,
            // never the emulated right D-pad or unrelated stick buttons.
            if (isBlissBox)
            {
                // Only accept axes which were neutral at initial detection:
                // trigger-like axes resting at -1 must not hold a direction
                // forever or block the button binding capture screen.
                static bool gpaAxisChecked[GLFW_JOYSTICK_LAST + 1] = {};
                static bool gpaAxisCentered[GLFW_JOYSTICK_LAST + 1] = {};
                if (!gpaAxisChecked[jid])
                {
                    gpaAxisChecked[jid] = true;
                    gpaAxisCentered[jid] = axes && axisCount >= 2 &&
                        axes[0] > -0.3f && axes[0] < 0.3f &&
                        axes[1] > -0.3f && axes[1] < 0.3f;
                }
                if (gpaAxisCentered[jid])
                {
                    axis(0, EmuButton_Left, EmuButton_Right);
                    axis(1, EmuButton_Up, EmuButton_Down);
                }
            }
            else
            {
                axis(0, EmuButton_LeftStickLeft, EmuButton_LeftStickRight);
                axis(1, EmuButton_LeftStickUp, EmuButton_LeftStickDown);
            }
            if (!isBlissBox && !rightAxesChecked[jid])
            {
                rightAxesChecked[jid] = true;
                hasCenteredRightAxes[jid] = axes && axisCount >= 4 &&
                    axes[2] > -0.3f && axes[2] < 0.3f &&
                    axes[3] > -0.3f && axes[3] < 0.3f;
            }
            if (!isBlissBox && hasCenteredRightAxes[jid])
            {
                axis(2, EmuButton_RightStickLeft, EmuButton_RightStickRight);
                axis(3, EmuButton_RightStickUp, EmuButton_RightStickDown);
            }
        }
        SetGpaAdapterActive(gpaDetected);
    }

#ifdef _WIN32
    // XInput, loaded when first needed (no import library to link; the DLL
    // Windows 8+ has first). Ordinal 100 is XInputGetStateEx - the same, plus
    // the Guide button (0x0400).
    using GetStateFn = DWORD(WINAPI *)(DWORD, XINPUT_STATE *);
    GetStateFn LoadXInput()
    {
        static bool tried = false;
        static GetStateFn getState = nullptr;
        if (tried)
            return getState;
        tried = true;
        for (const char *dll : {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"})
        {
            HMODULE module = LoadLibraryA(dll);
            if (!module)
                continue;
            getState = reinterpret_cast<GetStateFn>(reinterpret_cast<void *>(GetProcAddress(module, MAKEINTRESOURCEA(100))));
            if (!getState)
                getState = reinterpret_cast<GetStateFn>(reinterpret_cast<void *>(GetProcAddress(module, "XInputGetState")));
            if (getState)
                break;
        }
        return getState;
    }

    void FromXInput(DesktopGamepad &out)
    {
        GetStateFn getState = LoadXInput();
        if (!getState)
            return;
        // Asking an empty slot is slow (it looks for the pad each time): those
        // are asked again only once a second.
        using Clock = std::chrono::steady_clock;
        static bool connected[XUSER_MAX_COUNT] = {};
        static Clock::time_point nextLook[XUSER_MAX_COUNT] = {};
        const Clock::time_point now = Clock::now();
        for (DWORD slot = 0; slot < XUSER_MAX_COUNT; ++slot)
        {
            if (!connected[slot] && now < nextLook[slot])
                continue;
            XINPUT_STATE state{};
            connected[slot] = getState(slot, &state) == ERROR_SUCCESS;
            if (!connected[slot])
            {
                nextLook[slot] = now + std::chrono::seconds(1);
                continue;
            }
            const XINPUT_GAMEPAD &pad = state.Gamepad;
            auto button = [&](WORD mask, int emuButton)
            {
                if (pad.wButtons & mask)
                    out.bits |= ButtonMapping[emuButton];
            };
            button(XINPUT_GAMEPAD_A, EmuButton_A);
            button(XINPUT_GAMEPAD_B, EmuButton_B);
            button(XINPUT_GAMEPAD_X, EmuButton_X);
            button(XINPUT_GAMEPAD_Y, EmuButton_Y);
            button(XINPUT_GAMEPAD_LEFT_SHOULDER, EmuButton_LShoulder);
            button(XINPUT_GAMEPAD_RIGHT_SHOULDER, EmuButton_RShoulder);
            button(XINPUT_GAMEPAD_BACK, EmuButton_Back);
            button(XINPUT_GAMEPAD_START, EmuButton_Enter);
            button(XINPUT_GAMEPAD_DPAD_UP, EmuButton_Up);
            button(XINPUT_GAMEPAD_DPAD_DOWN, EmuButton_Down);
            button(XINPUT_GAMEPAD_DPAD_LEFT, EmuButton_Left);
            button(XINPUT_GAMEPAD_DPAD_RIGHT, EmuButton_Right);
            // (XInput's sticks: up is positive - GLFW's is negative)
            constexpr int dead = static_cast<int>(32767 * kDeadzone);
            auto axis = [&](int value, int negative, int positive)
            {
                if (value < -dead)
                    out.bits |= ButtonMapping[negative];
                if (value > dead)
                    out.bits |= ButtonMapping[positive];
            };
            axis(pad.sThumbLX, EmuButton_LeftStickLeft, EmuButton_LeftStickRight);
            axis(pad.sThumbLY, EmuButton_LeftStickDown, EmuButton_LeftStickUp);
            axis(pad.sThumbRX, EmuButton_RightStickLeft, EmuButton_RightStickRight);
            axis(pad.sThumbRY, EmuButton_RightStickDown, EmuButton_RightStickUp);
            if (pad.bLeftTrigger > 127)
                out.bits |= ButtonMapping[EmuButton_L2];
            if (pad.bRightTrigger > 127)
                out.bits |= ButtonMapping[EmuButton_R2];
            if ((pad.wButtons & 0x0400) ||
                ((pad.wButtons & XINPUT_GAMEPAD_BACK) && (pad.wButtons & XINPUT_GAMEPAD_START)))
                out.menu = true;
        }
    }
#endif
} // namespace

void SetVirtualBoyControllerMode(bool enabled)
{
    g_virtualBoyControllerMode = enabled;
    if (!enabled)
        ButtonMapper::SetGpaAdapterActive(false);
}

DesktopGamepad PollDesktopGamepads()
{
    DesktopGamepad out;
    FromGlfw(out);
    FromUnmappedGlfw(out);
#ifdef _WIN32
    FromXInput(out);
#endif
    return out;
}
