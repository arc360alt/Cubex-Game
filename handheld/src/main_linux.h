#ifndef MAIN_LINUX_H__
#define MAIN_LINUX_H__

/*
 * Linux entry point for Minecraft PE
 *
 * Uses SDL2 for windowing/input and desktop OpenGL (legacy compat, 2.1).
 *
 * Build with: -DLINUX -DPOSIX
 * Dependencies: libsdl2-dev libpng-dev zlib1g-dev libopenal-dev libgl1-mesa-dev
 *   sudo apt-get install libsdl2-dev libpng-dev zlib1g-dev libopenal-dev libgl1-mesa-dev
 */

#include <SDL.h>
#include <unistd.h>
#include <cstdio>
#include <string>

#include "App.h"
#include "platform/input/Mouse.h"
#include "platform/input/Multitouch.h"
#include "platform/input/Keyboard.h"
#include "AppPlatform_linux.h"

static int   g_width  = 854;
static int   g_height = 480;
static bool  g_running = true;
static int   g_mouseX = 0;
static int   g_mouseY = 0;

static SDL_Window*   g_sdlWindow  = NULL;
static SDL_GLContext g_glContext   = NULL;

// ----------------------------------------------------------------------------
// Gamepad state
// ----------------------------------------------------------------------------
static SDL_GameController* g_controller = NULL;

// Deadzone threshold (SDL axis range: -32768 to 32767)
static const int CONTROLLER_DEADZONE = 8000;

// Right stick axis values — updated from SDL_CONTROLLERAXISMOTION events,
// consumed every frame in the main loop to produce smooth camera movement.
static float g_rightStickX = 0.0f;
static float g_rightStickY = 0.0f;

// Sensitivity multiplier for the right stick → mouse-look mapping.
// Tune this value to taste (higher = faster camera).
static const float STICK_LOOK_SCALE = 8.0f;

// Track which virtual keys are currently held down by the gamepad so we can
// release them cleanly when the button/stick is released.
static bool g_padW = false, g_padA = false, g_padS = false, g_padD = false;

// Track trigger press state to generate click down/up pairs.
static bool g_triggerLeft  = false; // left trigger  → left click  (mine/attack)
static bool g_triggerRight = false; // right trigger → right click (place/use)

// Apply deadzone and normalise an axis value to [-1, 1].
// Returns 0 when the axis is within the dead zone.
static float applyDeadzone(Sint16 raw) {
    if (raw >  CONTROLLER_DEADZONE) return  (raw - CONTROLLER_DEADZONE) / (float)(32767 - CONTROLLER_DEADZONE);
    if (raw < -CONTROLLER_DEADZONE) return  (raw + CONTROLLER_DEADZONE) / (float)(32767 - CONTROLLER_DEADZONE);
    return 0.0f;
}

// Press or release a game key only when the state actually changes.
static void setGameKey(unsigned char key, bool& tracked, bool pressed) {
    if (pressed == tracked) return;
    tracked = pressed;
    Keyboard::feed(key, pressed ? 1 : 0);
}

// Map SDL2 keycodes to the game's internal key codes (matching main_rpi.h mapping)
static unsigned char transformKey(SDL_Keycode key) {
    switch (key) {
        case SDLK_LSHIFT:  return Keyboard::KEY_LSHIFT;
        case SDLK_LCTRL:   return Keyboard::KEY_LCTRL;
        case SDLK_DOWN:    return Keyboard::KEY_DOWN;
        case SDLK_UP:      return Keyboard::KEY_UP;
        case SDLK_LEFT:    return Keyboard::KEY_LEFT;
        case SDLK_RIGHT:   return Keyboard::KEY_RIGHT;
        case SDLK_HOME:    return Keyboard::KEY_HOME;
        case SDLK_END:     return Keyboard::KEY_END;
        case SDLK_DELETE:  return Keyboard::KEY_DELETE;
        case SDLK_SPACE:   return Keyboard::KEY_SPACE;
        case SDLK_RETURN:  return 13;
        case SDLK_KP_ENTER:return 13;
        case SDLK_ESCAPE:  return Keyboard::KEY_ESCAPE;
        case SDLK_BACKSPACE: return Keyboard::KEY_BACKSPACE;
        case SDLK_TAB:     return 250;
        case SDLK_RSHIFT:  return Keyboard::KEY_RSHIFT;
        case SDLK_RCTRL:   return Keyboard::KEY_RCTRL;
        case SDLK_LALT:    return Keyboard::KEY_LALT;
        case SDLK_RALT:    return Keyboard::KEY_RALT;
        case SDLK_CAPSLOCK:return Keyboard::KEY_CAPSLOCK;
        case SDLK_PAGEUP:  return Keyboard::KEY_PAGEUP;
        case SDLK_PAGEDOWN:return Keyboard::KEY_PAGEDOWN;
        case SDLK_INSERT:  return Keyboard::KEY_INSERT;
        case SDLK_SEMICOLON:   return Keyboard::KEY_SEMICOLON;
        case SDLK_EQUALS:      return Keyboard::KEY_EQUALS;
        case SDLK_COMMA:       return Keyboard::KEY_COMMA;
        case SDLK_MINUS:       return Keyboard::KEY_MINUS;
        case SDLK_PERIOD:      return Keyboard::KEY_PERIOD;
        case SDLK_SLASH:       return Keyboard::KEY_SLASH;
        case SDLK_BACKQUOTE:   return Keyboard::KEY_GRAVE;
        case SDLK_LEFTBRACKET: return Keyboard::KEY_LBRACKET;
        case SDLK_BACKSLASH:   return Keyboard::KEY_BACKSLASH;
        case SDLK_RIGHTBRACKET:return Keyboard::KEY_RBRACKET;
        case SDLK_QUOTE:       return Keyboard::KEY_APOSTROPHE;
        case SDLK_F1:      return Keyboard::KEY_F1;
        case SDLK_F2:      return Keyboard::KEY_F2;
        case SDLK_F3:      return Keyboard::KEY_F3;
        case SDLK_F4:      return Keyboard::KEY_F4;
        case SDLK_F5:      return Keyboard::KEY_F5;
        case SDLK_F6:      return Keyboard::KEY_F6;
        case SDLK_F7:      return Keyboard::KEY_F7;
        case SDLK_F8:      return Keyboard::KEY_F8;
        case SDLK_F9:      return Keyboard::KEY_F9;
        case SDLK_F10:     return Keyboard::KEY_F10;
        case SDLK_F11:     return Keyboard::KEY_F11;
        case SDLK_F12:     return Keyboard::KEY_F12;
        default:           break;
    }
    if (key >= 'a' && key <= 'z') return (unsigned char)(key - 32);
    if (key >= '0' && key <= '9') return (unsigned char)key;
    return 0;
}

// Trackpads send many small fractional wheel deltas whose integer part is 0;
// accumulate the precise value and emit whole scroll ticks.
static float g_wheelAccum = 0.0f;

static int handleEvents(App* app) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_QUIT:
                return -1;

            case SDL_KEYDOWN: {
                unsigned char k = transformKey(event.key.keysym.sym);
                if (k) Keyboard::feed(k, 1);
                break;
            }
            case SDL_KEYUP: {
                unsigned char k = transformKey(event.key.keysym.sym);
                if (k) Keyboard::feed(k, 0);
                break;
            }
            case SDL_TEXTINPUT: {
                for (const char* p = event.text.text; *p; ++p)
                    if ((unsigned char)*p >= 32)
                        Keyboard::feedText((unsigned char)*p);
                break;
            }
            case SDL_MOUSEBUTTONDOWN: {
                bool left = (event.button.button == SDL_BUTTON_LEFT);
                char btn  = left ? 1 : 2;
                Mouse::feed(btn, 1, event.button.x, event.button.y);
                Multitouch::feed(btn, 1, event.button.x, event.button.y, 0);
                break;
            }
            case SDL_MOUSEBUTTONUP: {
                bool left = (event.button.button == SDL_BUTTON_LEFT);
                char btn  = left ? 1 : 2;
                Mouse::feed(btn, 0, event.button.x, event.button.y);
                Multitouch::feed(btn, 0, event.button.x, event.button.y, 0);
                break;
            }
            case SDL_MOUSEWHEEL: {
                float dy = event.wheel.preciseY;
                Mouse::feedScroll(event.wheel.preciseX, dy);
                if ((dy > 0) != (g_wheelAccum > 0)) g_wheelAccum = 0.0f; // direction changed
                g_wheelAccum += dy;
                int ticks = (int)g_wheelAccum;
                if (ticks != 0) {
                    g_wheelAccum -= ticks;
                    Mouse::feed(3, 1, g_mouseX, g_mouseY, 0, ticks);
                }
                break;
            }
            case SDL_MOUSEMOTION: {
                float x = (float)event.motion.x;
                float y = (float)event.motion.y;
                g_mouseX = event.motion.x;
                g_mouseY = event.motion.y;
                Mouse::feed(0, 0, x, y, event.motion.xrel, event.motion.yrel);
                Multitouch::feed(0, 0, x, y, 0);
                break;
            }
            case SDL_WINDOWEVENT: {
                if (event.window.event == SDL_WINDOWEVENT_RESIZED ||
                    event.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                    g_width  = event.window.data1;
                    g_height = event.window.data2;
                    if (app) app->setSize(g_width, g_height);
                }
                break;
            }

            // ----------------------------------------------------------------
            // Gamepad device connect / disconnect
            // ----------------------------------------------------------------
            case SDL_CONTROLLERDEVICEADDED: {
                if (!g_controller) {
                    g_controller = SDL_GameControllerOpen(event.cdevice.which);
                    if (g_controller)
                        printf("[gamepad] Controller connected: %s\n",
                               SDL_GameControllerName(g_controller));
                }
                break;
            }
            case SDL_CONTROLLERDEVICEREMOVED: {
                if (g_controller) {
                    SDL_GameController* removed =
                        SDL_GameControllerFromInstanceID(event.cdevice.which);
                    if (removed == g_controller) {
                        printf("[gamepad] Controller disconnected.\n");
                        SDL_GameControllerClose(g_controller);
                        g_controller = NULL;
                        // Release any gamepad-held keys/buttons
                        if (g_padW) { Keyboard::feed(Keyboard::KEY_W, 0); g_padW = false; }
                        if (g_padA) { Keyboard::feed(Keyboard::KEY_A, 0); g_padA = false; }
                        if (g_padS) { Keyboard::feed(Keyboard::KEY_S, 0); g_padS = false; }
                        if (g_padD) { Keyboard::feed(Keyboard::KEY_D, 0); g_padD = false; }
                        if (g_triggerLeft)  { Mouse::feed(1, 0, g_mouseX, g_mouseY); g_triggerLeft  = false; }
                        if (g_triggerRight) { Mouse::feed(2, 0, g_mouseX, g_mouseY); g_triggerRight = false; }
                        g_rightStickX = g_rightStickY = 0.0f;
                    }
                }
                break;
            }

            // ----------------------------------------------------------------
            // Gamepad button press / release
            // ----------------------------------------------------------------
            case SDL_CONTROLLERBUTTONDOWN:
            case SDL_CONTROLLERBUTTONUP: {
                bool down = (event.type == SDL_CONTROLLERBUTTONDOWN);
                int  val  = down ? 1 : 0;
                switch (event.cbutton.button) {
                    // Face buttons
                    case SDL_CONTROLLER_BUTTON_A:
                        Keyboard::feed(Keyboard::KEY_SPACE, val);      // jump
                        break;
                    case SDL_CONTROLLER_BUTTON_B:
                        Keyboard::feed(Keyboard::KEY_ESCAPE, val);     // pause / back
                        break;
                    case SDL_CONTROLLER_BUTTON_X:
                        Mouse::feed(1, (char)val, g_mouseX, g_mouseY); // left click (mine)
                        break;
                    case SDL_CONTROLLER_BUTTON_Y:
                        Mouse::feed(2, (char)val, g_mouseX, g_mouseY); // right click (place)
                        break;

                    // Shoulder buttons — hotbar scroll (fire once on press)
                    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:
                        if (down)
                            Mouse::feed(3, 1, g_mouseX, g_mouseY, 0,  1); // scroll left
                        break;
                    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:
                        if (down)
                            Mouse::feed(3, 1, g_mouseX, g_mouseY, 0, -1); // scroll right
                        break;

                    // D-pad
                    case SDL_CONTROLLER_BUTTON_DPAD_UP:
                        Keyboard::feed(Keyboard::KEY_W, val);
                        break;
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN:
                        Keyboard::feed(Keyboard::KEY_S, val);
                        break;
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT:
                        Keyboard::feed(Keyboard::KEY_A, val);
                        break;
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:
                        Keyboard::feed(Keyboard::KEY_D, val);
                        break;

                    // Menu buttons
                    case SDL_CONTROLLER_BUTTON_START:
                        Keyboard::feed(Keyboard::KEY_ESCAPE, val);     // pause
                        break;
                    case SDL_CONTROLLER_BUTTON_BACK:
                        Keyboard::feed(Keyboard::KEY_E, val);          // inventory
                        break;

                    default:
                        break;
                }
                break;
            }

            // ----------------------------------------------------------------
            // Gamepad axis motion
            // ----------------------------------------------------------------
            case SDL_CONTROLLERAXISMOTION: {
                Sint16 raw = event.caxis.value;
                float  v   = applyDeadzone(raw);

                switch (event.caxis.axis) {
                    // Left stick X → A/D (strafe)
                    case SDL_CONTROLLER_AXIS_LEFTX:
                        setGameKey(Keyboard::KEY_A, g_padA, v < -0.3f);
                        setGameKey(Keyboard::KEY_D, g_padD, v >  0.3f);
                        break;

                    // Left stick Y → W/S (forward/back) — axis positive = down
                    case SDL_CONTROLLER_AXIS_LEFTY:
                        setGameKey(Keyboard::KEY_W, g_padW, v < -0.3f);
                        setGameKey(Keyboard::KEY_S, g_padS, v >  0.3f);
                        break;

                    // Right stick — accumulate for smooth per-frame camera input
                    case SDL_CONTROLLER_AXIS_RIGHTX:
                        g_rightStickX = v;
                        break;
                    case SDL_CONTROLLER_AXIS_RIGHTY:
                        g_rightStickY = v;
                        break;

                    // Left trigger (axis 4) → left click (mine/attack)
                    case SDL_CONTROLLER_AXIS_TRIGGERLEFT: {
                        // Trigger range: 0..32767; treat >25% as pressed
                        bool pressed = (raw > 8192);
                        if (pressed != g_triggerLeft) {
                            g_triggerLeft = pressed;
                            Mouse::feed(1, (char)(pressed ? 1 : 0), g_mouseX, g_mouseY);
                        }
                        break;
                    }

                    // Right trigger (axis 5) → right click (place/use)
                    case SDL_CONTROLLER_AXIS_TRIGGERRIGHT: {
                        bool pressed = (raw > 8192);
                        if (pressed != g_triggerRight) {
                            g_triggerRight = pressed;
                            Mouse::feed(2, (char)(pressed ? 1 : 0), g_mouseX, g_mouseY);
                        }
                        break;
                    }

                    default:
                        break;
                }
                break;
            }

            default:
                break;
        }
    }
    return 0;
}

int main(int argc, char** argv) {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) < 0) {
        printf("Couldn't initialize SDL: %s\n", SDL_GetError());
        return -1;
    }

    // Request a legacy/compatibility OpenGL 2.1 context so the fixed-function
    // pipeline (glMatrixMode, glVertexPointer, etc.) is available.
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,   16);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE,     8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE,   8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE,    8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE,   8);

    g_sdlWindow = SDL_CreateWindow(
        "Cubex (Linux)",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        g_width, g_height,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_SHOWN
    );
    if (!g_sdlWindow) {
        printf("Couldn't create SDL window: %s\n", SDL_GetError());
        SDL_Quit();
        return -2;
    }

    g_glContext = SDL_GL_CreateContext(g_sdlWindow);
    if (!g_glContext) {
        printf("Couldn't create OpenGL context: %s\n", SDL_GetError());
        SDL_DestroyWindow(g_sdlWindow);
        SDL_Quit();
        return -3;
    }

    SDL_GL_SetSwapInterval(1); // default before options are loaded

    // glInit() is a no-op on LINUX (skips glewInit)
    glInit();

    // Change working directory to the binary's location so relative asset
    // paths like "data/images/" resolve correctly.
    std::string binPath = argv[0];
    size_t slash = binPath.find_last_of("/\\");
    if (slash != std::string::npos) {
        binPath = binPath.substr(0, slash);
        chdir(binPath.c_str());
    }

    // Open any already-connected controllers (plugged in before launch)
    for (int i = 0; i < SDL_NumJoysticks(); ++i) {
        if (SDL_IsGameController(i) && !g_controller) {
            g_controller = SDL_GameControllerOpen(i);
            if (g_controller)
                printf("[gamepad] Controller opened at startup: %s\n",
                       SDL_GameControllerName(g_controller));
        }
    }


    // Parse command-line arguments for username and skin
    std::string cliUsername = "";
    std::string cliSkinPath = "";
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--username" && i + 1 < argc) {
            cliUsername = argv[++i];
        } else if (arg == "--skin" && i + 1 < argc) {
            cliSkinPath = argv[++i];
        }
    }


    MAIN_CLASS* app = new MAIN_CLASS();

    // Store saves in ~/.local/share/minecraft/ (XDG base dir standard)
    const char* xdgData = getenv("XDG_DATA_HOME");
    std::string storagePath;
    if (xdgData) {
        storagePath = std::string(xdgData) + "/minecraft/";
    } else {
#ifdef _WIN32
        // Windows: %APPDATA%\.cubex
        const char* appData = getenv("APPDATA");
        storagePath = appData ? std::string(appData) + "/.cubex/" : ".minecraft/";
#else
        const char* home = getenv("HOME");
        storagePath = home
            ? std::string(home) + "/.local/share/minecraft/"
            : ".minecraft/";
#endif
    }
    app->externalStoragePath      = storagePath;
    app->externalCacheStoragePath = storagePath;

    AppContext    context;
    AppPlatform_linux platform;
    context.doRender  = true;
    context.platform  = &platform;

    // Call through base App* to avoid name hiding by NinecraftApp::init()
    static_cast<App*>(app)->init(context);
    app->setSize(g_width, g_height);

    // Override username and skin after options are loaded
    if (!cliUsername.empty()) {
        app->options.username = cliUsername;
        app->options.save();
    }
    if (!cliSkinPath.empty()) {
        app->options.skinPath = cliSkinPath;
        app->options.save();
    }

    int currentSwapInterval = 1;
    while (g_running && !app->wantToQuit()) {
        Uint64 frameStartCounter = SDL_GetPerformanceCounter();

        // Apply runtime graphics pacing settings from options.
        const int wantedSwapInterval = app->options.enableVsync ? 1 : 0;
        if (wantedSwapInterval != currentSwapInterval) {
            SDL_GL_SetSwapInterval(wantedSwapInterval);
            currentSwapInterval = wantedSwapInterval;
        }

        Mouse::clearScroll();
        if (handleEvents(app) != 0)
            break;

        // Right stick → per-frame camera look (smooth, continuous)
        if (g_controller && (g_rightStickX != 0.0f || g_rightStickY != 0.0f)) {
            short dx = (short)(g_rightStickX * STICK_LOOK_SCALE);
            short dy = (short)(g_rightStickY * STICK_LOOK_SCALE);
            if (dx != 0 || dy != 0) {
                // Feed as a mouse-move event with relative deltas only;
                // keep the reported absolute position at the screen centre so
                // the crosshair stays fixed while the controller is in use.
                short cx = (short)(g_width  / 2);
                short cy = (short)(g_height / 2);
                Mouse::feed(0, 0, cx, cy, dx, dy);
            }
        }

        app->update();

        // On Linux with NO_EGL, App::swapBuffers() is a no-op, so we swap here.
        SDL_GL_SwapWindow(g_sdlWindow);

        // Manual FPS cap only when VSync is off.
        if (!app->options.enableVsync) {
            int maxFps = app->options.maxFps;
            if (maxFps < 1) maxFps = 1;

            // 999999 is treated as "unlimited".
            if (maxFps < 999999) {
                const double targetMs = 1000.0 / (double)maxFps;
                Uint64 frameEndCounter = SDL_GetPerformanceCounter();
                double elapsedMs = (double)(frameEndCounter - frameStartCounter) * 1000.0 / (double)SDL_GetPerformanceFrequency();
                if (elapsedMs < targetMs) {
                    Uint32 sleepMs = (Uint32)(targetMs - elapsedMs);
                    if (sleepMs > 0)
                        SDL_Delay(sleepMs);
                }
            }
        }
    }

    delete app;
    context.platform->finish();

    if (g_controller) {
        SDL_GameControllerClose(g_controller);
        g_controller = NULL;
    }

    SDL_GL_DeleteContext(g_glContext);
    SDL_DestroyWindow(g_sdlWindow);
    SDL_Quit();

    return 0;
}

#endif /* MAIN_LINUX_H__ */
