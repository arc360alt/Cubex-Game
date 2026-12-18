#ifndef NET_MINECRAFT_CLIENT__Options_H__
#define NET_MINECRAFT_CLIENT__Options_H__

//package net.minecraft.client;

//#include "locale/Language.h"

#include <string>
#include <vector>
#include <cstdio>
#include "KeyMapping.h"
#include "../platform/input/Keyboard.h"
#include "../util/StringUtils.h"
#include "OptionsFile.h"

class Minecraft;
typedef std::vector<std::string> StringVector;

class Options
{
public:
    class Option
	{
        const bool _isProgress;
        const bool _isBoolean;
        const std::string _captionId;
		const int _ordinal;

	public:
		static const Option MUSIC;
		static const Option SOUND;
		static const Option INVERT_MOUSE;
		static const Option SENSITIVITY;
		static const Option RENDER_DISTANCE;
		static const Option VIEW_BOBBING;
		static const Option ANAGLYPH;
		static const Option LIMIT_FRAMERATE;
		static const Option DIFFICULTY;
		static const Option GRAPHICS;
		static const Option AMBIENT_OCCLUSION;
		static const Option GUI_SCALE;
		static const Option VSYNC;
		static const Option MAX_FPS;
        
		static const Option THIRD_PERSON;
		static const Option HIDE_GUI;
		static const Option SERVER_VISIBLE;
		static const Option LEFT_HANDED;
		static const Option USE_TOUCHSCREEN;
		static const Option USE_TOUCH_JOYPAD;
		static const Option DESTROY_VIBRATION;
		static const Option AUTO_JUMP;
		static const Option ALEX_SKIN;

		static const Option PIXELS_PER_MILLIMETER;
		static const Option FOV;

		/*
        static Option* getItem(int id) {
            for (Option item : Option.values()) {
                if (item.getId() == id) {
                    return item;
                }
            }
            return NULL;
        }
		*/

        Option(int ordinal, const std::string& captionId, bool hasProgress, bool isBoolean)
		:	_captionId(captionId),
			_isProgress(hasProgress),
			_isBoolean(isBoolean),
			_ordinal(ordinal)
		{}

        bool isProgress() const {
            return _isProgress;
        }

        bool isBoolean() const {
            return _isBoolean;
        }

		bool isInt() const {
			return (!_isBoolean && !_isProgress);
		}

        int getId() {
            return _ordinal;
        }

        std::string getCaptionId() const {
            return _captionId;
        }
    };

private:
	static const float SOUND_MIN_VALUE;
	static const float SOUND_MAX_VALUE;
	static const float MUSIC_MIN_VALUE;
	static const float MUSIC_MAX_VALUE;
	static const float SENSITIVITY_MIN_VALUE;
	static const float SENSITIVITY_MAX_VALUE;
	static const float PIXELS_PER_MILLIMETER_MIN_VALUE;
	static const float PIXELS_PER_MILLIMETER_MAX_VALUE;
	static const float FOV_MIN_VALUE;
	static const float FOV_MAX_VALUE;
	static const int DIFFICULY_LEVELS[];
public:
    static const char* RENDER_DISTANCE_NAMES[];
    static const char* DIFFICULTY_NAMES[];
    static const char* GUI_SCALE[];

	// GUI scale: guiScale is 0 for auto, otherwise the scale x100 (650 = 6.5x).
	static const int GUI_SCALE_STEP = 50;      // slider steps of 0.5x
	static float autoGuiScale(int width, int height);
	static float maxGuiScale(int width, int height);
	static float effectiveGuiScale(int setting, int width, int height);
	static void guiScaleSteps(int width, int height, std::vector<int>& out);
	static std::string guiScaleText(int setting);
	static int sanitizeGuiScale(int setting);
	static bool debugGl;

	float music;
    float sound;
    float sensitivity;
    bool invertYMouse;
    int viewDistance;
    bool bobView;
    bool anaglyph3d;
    bool limitFramerate;
    bool fancyGraphics;
    bool ambientOcclusion;
	bool useMouseForDigging;
	bool isLeftHanded;
	bool destroyVibration;
	bool autoJump;
	bool alexSkin;
	bool enableVsync;
	int maxFps;
    //std::string skin;

    KeyMapping keyUp;
    KeyMapping keyLeft;
    KeyMapping keyDown;
    KeyMapping keyRight;
    KeyMapping keyJump;
    KeyMapping keyBuild;
    KeyMapping keyDrop;
    KeyMapping keyChat;
    KeyMapping keyFog;
    KeyMapping keySneak;
    KeyMapping keySprint;
	KeyMapping keyCraft;
	KeyMapping keyDestroy;
	KeyMapping keyUse;

	// The rest of the PC keys (see initDefaultValues)
	KeyMapping keyZoom;
	KeyMapping keyPerspective;
	KeyMapping keyFly;
	KeyMapping keyOffhand;   // swap the selected item with the offhand one
	KeyMapping keyPlayerList;
	KeyMapping keyMap;
	KeyMapping keyHideGui;
	KeyMapping keyScreenshot;
	KeyMapping keyDebug;
	KeyMapping keyReleaseMouse;
	KeyMapping keyHotbar[9];

	// Everything the Controls screen lets you change, in its order (each
	// is saved in options.txt under its name)
	struct KeyBinding { KeyMapping* mapping; const char* label; const char* category; };
	std::vector<KeyBinding> keyBindings();
	// The hotbar slot (0-8) a key selects, or -1
	int hotbarSlotForKey(int key) const {
		for (int i = 0; i < 9; ++i) if (key != 0 && keyHotbar[i].key == key) return i;
		return -1;
	}

	KeyMapping keyMenuNext;
	KeyMapping keyMenuPrevious;
	KeyMapping keyMenuOk;
	KeyMapping keyMenuCancel;

    KeyMapping* keyMappings[17];

	/*protected*/ Minecraft* minecraft;
    ///*private*/ File optionsFile;

    int difficulty;
    bool hideGui;
    int thirdPersonView; // 0=first-person, 1=back third-person, 2=front third-person
    bool renderDebug;

    bool isFlying;
    bool smoothCamera;
    bool fixedCamera;
    float flySpeed;
    float cameraSpeed;
    int guiScale;
	std::string username;

	bool serverVisible;
	bool isJoyTouchArea;
	bool useTouchScreen;
	float pixelsPerMillimeter;
	float fieldOfView;
	std::string skinPath;
	std::string accountToken;
	std::string accountUsername;
	// Stable id for this account (never changes, even across username
	// renames). Shown on the account page; kept in sync by BackendClient's
	// login/register/verify calls.
	std::string accountUuid;
	// Name of the selected admin-provided cape ("" = none). Mirrors the
	// account's server-side `cape` field once logged in; applied to the local
	// player's model via LocalPlayer/OptionsScreen.
	std::string capeName;
	std::string backendUrl;
	std::string getCustomSkinGamePath();
    Options(Minecraft* minecraft, const std::string& workingDirectory)
	:	minecraft(minecraft)
	{
        //optionsFile = /*new*/ File(workingDirectory, "options.txt");
        initDefaultValues();

		load();
    }

	Options()
	:	minecraft(NULL)
	{
		
	}

	void initDefaultValues();

    std::string getKeyDescription(int i) {
        //Language language = Language.getInstance();
        //return language.getElement(keyMappings[i].name);
		return "Options::getKeyDescription not implemented";
    }

    std::string getKeyMessage(int i) {
        //return Keyboard.getKeyName(keyMappings[i].key);
		return "Options::getKeyMessage not implemented";
    }

    void setKey(int i, int key) {
        keyMappings[i]->key = key;
        save();
    }

    void set(const Option* item, float value) {
        if (item == &Option::MUSIC) {
            music = value;
            //minecraft.soundEngine.updateOptions();
        } else if (item == &Option::SOUND) {
            sound = value;
            //minecraft.soundEngine.updateOptions();
        } else if (item == &Option::SENSITIVITY) {
            sensitivity = value;
		} else if (item == &Option::PIXELS_PER_MILLIMETER) {
			 pixelsPerMillimeter = value;
		} else if (item == &Option::FOV) {
			fieldOfView = value;
		}
		notifyOptionUpdate(item, value);
		save();
    }
	void set(const Option* item, int value) {
		if(item == &Option::DIFFICULTY) {
			difficulty = value;
			if (difficulty < DIFFICULY_LEVELS[0] || difficulty > DIFFICULY_LEVELS[3]) {
				difficulty = DIFFICULY_LEVELS[2];   // (normal)
			}
		} else if (item == &Option::RENDER_DISTANCE) {
			viewDistance = value & 7;
		} else if (item == &Option::GUI_SCALE) {
			guiScale = sanitizeGuiScale(value);
		} else if (item == &Option::MAX_FPS) {
			if (value < 1) value = 1;
			if (value > 240 && value != 999999) value = 999999;
			maxFps = value;
		} else if (item == &Option::GRAPHICS) {
			fancyGraphics = value != 0;
		}
		notifyOptionUpdate(item, value);
		save();
	}

    void toggle(const Option* option, int dir) {
        if (option == &Option::INVERT_MOUSE)	invertYMouse = !invertYMouse;
        if (option == &Option::RENDER_DISTANCE) viewDistance = (viewDistance + dir) & 7;
        if (option == &Option::VIEW_BOBBING)	bobView = !bobView;
		if (option == &Option::THIRD_PERSON)	thirdPersonView = (thirdPersonView + 1) % 3;
		if (option == &Option::HIDE_GUI)		hideGui = !hideGui;
		if (option == &Option::SERVER_VISIBLE)		serverVisible = !serverVisible;
		if (option == &Option::LEFT_HANDED) isLeftHanded = !isLeftHanded;
		if (option == &Option::USE_TOUCHSCREEN) useTouchScreen = !useTouchScreen;
		if (option == &Option::USE_TOUCH_JOYPAD) isJoyTouchArea = !isJoyTouchArea;
		if (option == &Option::DESTROY_VIBRATION) destroyVibration = !destroyVibration;
		if (option == &Option::AUTO_JUMP) autoJump = !autoJump;
		if (option == &Option::ALEX_SKIN) alexSkin = !alexSkin;
		if (option == &Option::ANAGLYPH) {
            anaglyph3d = !anaglyph3d;
            //minecraft->textures.reloadAll();
        }
        if (option == &Option::LIMIT_FRAMERATE) limitFramerate = !limitFramerate;
		if (option == &Option::VSYNC) enableVsync = !enableVsync;
        if (option == &Option::DIFFICULTY) {
			const int difficultyLevelsNum = 4;
			int difficultyIndex = 0;
			for (int i = 0; i < difficultyLevelsNum; ++i) {
				if (DIFFICULY_LEVELS[i] == difficulty) {
					difficultyIndex = i;
					break;
				}
			}
			difficultyIndex += dir;
			while (difficultyIndex < 0) difficultyIndex += difficultyLevelsNum;
			difficulty = DIFFICULY_LEVELS[difficultyIndex % difficultyLevelsNum];
		}
        if (option == &Option::GRAPHICS) {
            fancyGraphics = !fancyGraphics;
            //minecraft->levelRenderer.allChanged();
        }
        if (option == &Option::AMBIENT_OCCLUSION) {
            ambientOcclusion = !ambientOcclusion;
            syncAmbientOcclusion();
        }
		if (option->isBoolean()) {
			notifyOptionUpdate(option, getBooleanValue(option));
		} else {
			notifyOptionUpdate(option, getIntValue(option));
		}
        save();
    }

	int getIntValue(const Option* item) {
		if(item == &Option::DIFFICULTY) return difficulty;
		if(item == &Option::RENDER_DISTANCE) return viewDistance;
		if(item == &Option::GUI_SCALE) return guiScale;
		if(item == &Option::MAX_FPS) return maxFps;
		if(item == &Option::GRAPHICS) return fancyGraphics ? 1 : 0;
		return 0;
	}

    float getProgressValue(const Option* item) {
        if (item == &Option::MUSIC) return music;
        if (item == &Option::SOUND) return sound;
        if (item == &Option::SENSITIVITY) return sensitivity;
		if (item == &Option::PIXELS_PER_MILLIMETER) return pixelsPerMillimeter;
		if (item == &Option::FOV) return fieldOfView;
        return 0;
    }

    bool getBooleanValue(const Option* item) {
        if (item == &Option::INVERT_MOUSE)
            return invertYMouse;
        if (item == &Option::VIEW_BOBBING)
            return bobView;
        if (item == &Option::ANAGLYPH)
            return anaglyph3d;
        if (item == &Option::LIMIT_FRAMERATE)
            return limitFramerate;
		if (item == &Option::VSYNC)
			return enableVsync;
        if (item == &Option::AMBIENT_OCCLUSION)
            return ambientOcclusion;
        if (item == &Option::THIRD_PERSON)
            return thirdPersonView != 0;
        if (item == &Option::HIDE_GUI)
            return hideGui;
		if (item == &Option::SERVER_VISIBLE)
			return serverVisible;
		if (item == &Option::LEFT_HANDED)
			return isLeftHanded;
		if (item == &Option::USE_TOUCHSCREEN)
			return useTouchScreen;
		if (item == &Option::USE_TOUCH_JOYPAD)
			return isJoyTouchArea;
		if (item == &Option::DESTROY_VIBRATION)
			return destroyVibration;
		if (item == &Option::AUTO_JUMP)
			return autoJump;
		if (item == &Option::ALEX_SKIN)
			return alexSkin;
		return false;
	}

	float getProgrssMin(const Option* item) {
		if (item == &Option::MUSIC) return MUSIC_MIN_VALUE;
		if (item == &Option::SOUND) return SOUND_MIN_VALUE;
		if (item == &Option::SENSITIVITY) return SENSITIVITY_MIN_VALUE;
		if (item == &Option::PIXELS_PER_MILLIMETER) return PIXELS_PER_MILLIMETER_MIN_VALUE;
		if (item == &Option::FOV) return FOV_MIN_VALUE;
		return 0;
	}

	float getProgrssMax(const Option* item) {
		if (item == &Option::MUSIC) return MUSIC_MAX_VALUE;
		if (item == &Option::SOUND) return SOUND_MAX_VALUE;
		if (item == &Option::SENSITIVITY) return SENSITIVITY_MAX_VALUE;
		if (item == &Option::PIXELS_PER_MILLIMETER) return PIXELS_PER_MILLIMETER_MAX_VALUE;
		if (item == &Option::FOV) return FOV_MAX_VALUE;
		return 1.0f;
	}

	std::string getMessage(const Option* item);

	void setSettingsPath(const std::string& path);
	void update();
    void load();
    void save();
    void syncAmbientOcclusion();
	void addOptionToSaveOutput(StringVector& stringVector, std::string name, bool boolValue);
	void addOptionToSaveOutput(StringVector& stringVector, std::string name, float floatValue);
	void addOptionToSaveOutput(StringVector& stringVector, std::string name, int intValue);
	void addOptionToSaveOutput(StringVector& stringVector, std::string name, const std::string& value);
	void notifyOptionUpdate(const Option* option, bool value);
	void notifyOptionUpdate(const Option* option, float value);
	void notifyOptionUpdate(const Option* option, int value);
private:
    static bool readFloat(const std::string& string, float& value);
    static bool readInt(const std::string& string, int& value);
	static bool readBool(const std::string& string, bool& value);

private:
	OptionsFile optionsFile;
	
};

#endif /*NET_MINECRAFT_CLIENT__Options_H__*/
