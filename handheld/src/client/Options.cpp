#include "Options.h"
#include "OptionStrings.h"
#include "Minecraft.h"
#include "renderer/LevelRenderer.h"
#include "../platform/log.h"
#include "../world/Difficulty.h"
#include "../locale/I18n.h"
#include <algorithm>
#include <sstream>
#include <sys/stat.h>
#include <fstream>
/*static*/
bool Options::debugGl = false;

void Options::initDefaultValues() {
	difficulty = Difficulty::NORMAL;
	hideGui = false;
	thirdPersonView = 0;
	renderDebug = false;
	isFlying = false;
	smoothCamera = true;
	fixedCamera = false;
	flySpeed = 1;
	cameraSpeed = 1;
	skinPath = "";
	alexSkin = false;
	guiScale = 0;

	useMouseForDigging = false;
	destroyVibration = true;
	isLeftHanded = false;
	autoJump = true;
	enableVsync = true;
	maxFps = 120;

	isJoyTouchArea = false;

	music = 1;
	sound = 1;
	sensitivity = 0.5f;
	fieldOfView = 70.0f;
	invertYMouse = false;
	viewDistance = 2;
	bobView = true;
	anaglyph3d = false;
	limitFramerate = false;
	fancyGraphics = true;//false;
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	ambientOcclusion = true;   // smooth lighting, as modern versions have it on
#else
	ambientOcclusion = false;
#endif
	if(minecraft->supportNonTouchScreen())
		useTouchScreen = false;
	else
		useTouchScreen = true;
	pixelsPerMillimeter = minecraft->platform()->getPixelsPerMillimeter();
	//useMouseForDigging = true;

	//skin     = "Default";
	username = "Steve";
	skinPath = "";
	accountToken = "";
	accountUsername = "";
	accountUuid = "";
	capeName = "";
	backendUrl = "http://localhost:8080";
	serverVisible = true;

	keyUp	 = KeyMapping("key.forward", Keyboard::KEY_W);
	keyLeft  = KeyMapping("key.left", Keyboard::KEY_A);
	keyDown  = KeyMapping("key.back", Keyboard::KEY_S);
	keyRight = KeyMapping("key.right", Keyboard::KEY_D);
	keyJump  = KeyMapping("key.jump", Keyboard::KEY_SPACE);
	keyBuild = KeyMapping("key.inventory", Keyboard::KEY_E);
	keySneak = KeyMapping("key.sneak", Keyboard::KEY_LSHIFT);
	keySprint = KeyMapping("key.sprint", Keyboard::KEY_LCTRL);
#ifndef RPI
	keyCraft = KeyMapping("key.crafting", Keyboard::KEY_C);
	keyDrop  = KeyMapping("key.drop", Keyboard::KEY_Q);
	keyChat  = KeyMapping("key.chat", Keyboard::KEY_G);
	keyFog   = KeyMapping("key.fog", Keyboard::KEY_F);
	keyDestroy=KeyMapping("key.destroy", 88); // @todo @fix
	keyUse   = KeyMapping("key.use", Keyboard::KEY_U);
#endif

	keyZoom         = KeyMapping("key.zoom",         Keyboard::KEY_X);
	keyPerspective  = KeyMapping("key.perspective",  Keyboard::KEY_T);
	keyFly          = KeyMapping("key.fly",          'V');   // (F is the offhand, as in Java)
	keyOffhand      = KeyMapping("key.swapOffhand",  Keyboard::KEY_F);
	keyPlayerList   = KeyMapping("key.playerlist",   Keyboard::KEY_R);
	keyMap          = KeyMapping("key.map",          Keyboard::KEY_M);
	keyHideGui      = KeyMapping("key.hidegui",      Keyboard::KEY_F1);
	keyScreenshot   = KeyMapping("key.screenshot",   Keyboard::KEY_F2);
	keyDebug        = KeyMapping("key.debug",        Keyboard::KEY_F3);
	keyReleaseMouse = KeyMapping("key.releasemouse", 250);   // Tab
	for (int i = 0; i < 9; ++i) {
		char name[32];
		sprintf(name, "key.hotbar.%d", i + 1);
		keyHotbar[i] = KeyMapping(name, '1' + i);
	}

	//const int Unused = 99999;
	keyMenuNext     = KeyMapping("key.menu.next",     40);
	keyMenuPrevious = KeyMapping("key.menu.previous", 38);
	keyMenuOk       = KeyMapping("key.menu.ok",       13);
	keyMenuCancel   = KeyMapping("key.menu.cancel",   8);

	int k = 0;
	keyMappings[k++] = &keyUp;
	keyMappings[k++] = &keyLeft;
	keyMappings[k++] = &keyDown;
	keyMappings[k++] = &keyRight;
	keyMappings[k++] = &keyJump;
	keyMappings[k++] = &keySneak;
	keyMappings[k++] = &keyDrop;
	keyMappings[k++] = &keyBuild;
	keyMappings[k++] = &keyChat;
	keyMappings[k++] = &keyCraft;
	keyMappings[k++] = &keyFog;
	keyMappings[k++] = &keyDestroy;
	keyMappings[k++] = &keyUse;

	keyMappings[k++] = &keyMenuNext;
	keyMappings[k++] = &keyMenuPrevious;
	keyMappings[k++] = &keyMenuOk;
	keyMappings[k++] = &keyMenuCancel;

//	"Polymorphism" at it's worst. At least it's better to have it here
//	for now, then to have it spread all around the game code (even if
//	it would be slightly better performance with it inlined. Should
//  probably create separate subclasses (or read from file). @fix @todo.
#if defined(ANDROID) || defined(__APPLE__) || defined(RPI)
    viewDistance = 2;
    thirdPersonView = false;
	useMouseForDigging = false;
	fancyGraphics = false;

	//renderDebug = true;
	#if !defined(RPI)
		keyUp.key		= 19;
		keyDown.key		= 20;
		keyLeft.key		= 21;
		keyRight.key	= 22;
		keyJump.key		= 23;
		keyUse.key		= 103;
		keyDestroy.key	= 102;
		keyCraft.key    = 109;

		keyMenuNext.key     = 20;
		keyMenuPrevious.key = 19;
		keyMenuOk.key       = 23;
		keyMenuCancel.key   = 4;
	#endif
#endif

#if defined(RPI)
	username = "StevePi";
	sensitivity *= 0.4f;
	useMouseForDigging = true;
#endif

#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	keyDestroy.key = keyDestroy.defaultKey = 0;   // (the mouse does these on PC)
	keyUse.key = keyUse.defaultKey = 0;
	fancyGraphics = true;
	useMouseForDigging = true;
	autoJump = false;
	viewDistance = 0; // 0=far, 1=normal, 2=short, 3=tiny
	keyUp.key    = Keyboard::KEY_W;
	keyDown.key  = Keyboard::KEY_S;
	keyLeft.key  = Keyboard::KEY_A;
	keyRight.key = Keyboard::KEY_D;
	keyJump.key  = Keyboard::KEY_SPACE;
	keySneak.key = Keyboard::KEY_LSHIFT;
	keySprint.key = Keyboard::KEY_LCTRL;
#endif
}

const Options::Option
	Options::Option::MUSIC				 (0, "options.music",		true, false),
	Options::Option::SOUND				 (1, "options.sound",		true, false),
	Options::Option::INVERT_MOUSE		 (2, "options.invertMouse",	false, true),
	Options::Option::SENSITIVITY		 (3, "options.sensitivity",	true, false),
	Options::Option::RENDER_DISTANCE	 (4, "options.renderDistance",false, false),
	Options::Option::VIEW_BOBBING		 (5, "options.viewBobbing",	false, true),
	Options::Option::ANAGLYPH			 (6, "options.anaglyph",		false, true),
	Options::Option::LIMIT_FRAMERATE	 (7, "options.limitFramerate",false, true),
	Options::Option::DIFFICULTY			 (8, "options.difficulty",	false, false),
	Options::Option::GRAPHICS			 (9, "options.graphics",		false, false),
	Options::Option::AMBIENT_OCCLUSION	 (10, "options.ao",		false, true),
	Options::Option::GUI_SCALE			 (11, "options.guiScale",	false, false),
	Options::Option::VSYNC             (22, "options.vsync",         false, true),
	Options::Option::MAX_FPS           (23, "options.maxFps",        false, false),
	Options::Option::THIRD_PERSON		 (12, "options.thirdperson",	false, true),
    Options::Option::HIDE_GUI			 (13, "options.hidegui",     false, true),
	Options::Option::SERVER_VISIBLE		 (14, "options.servervisible", false, true),
	Options::Option::LEFT_HANDED		 (15, "options.lefthanded", false, true),
	Options::Option::USE_TOUCHSCREEN	 (16, "options.usetouchscreen", false, true),
	Options::Option::USE_TOUCH_JOYPAD	 (17, "options.usetouchpad", false, true),
	Options::Option::DESTROY_VIBRATION   (18, "options.destroyvibration", false, true),
	Options::Option::PIXELS_PER_MILLIMETER(19, "options.pixelspermilimeter", true, false),
	Options::Option::FOV                  (20, "options.fov",               true, false),
	Options::Option::AUTO_JUMP           (21, "options.autojump",          false, true),
	Options::Option::ALEX_SKIN           (24, "options.alexSkin",          false, true);

/* private */
const float Options::SOUND_MIN_VALUE = 0.0f;
const float Options::SOUND_MAX_VALUE = 1.0f;
const float Options::MUSIC_MIN_VALUE = 0.0f;
const float Options::MUSIC_MAX_VALUE = 1.0f;
const float Options::SENSITIVITY_MIN_VALUE = 0.0f;
const float Options::SENSITIVITY_MAX_VALUE = 1.0f;
const float Options::PIXELS_PER_MILLIMETER_MIN_VALUE = 3.0f;
const float Options::PIXELS_PER_MILLIMETER_MAX_VALUE = 4.0f;
const float Options::FOV_MIN_VALUE = 30.0f;
const float Options::FOV_MAX_VALUE = 110.0f;
const int Options::DIFFICULY_LEVELS[] = {
	0,
	1,
	2,
	3
};

/*private*/
const char* Options::RENDER_DISTANCE_NAMES[] = {
	"options.renderDistance.far",
	"options.renderDistance.normal",
	"options.renderDistance.short",
	"options.renderDistance.tiny",
	"options.renderDistance.vfar",
	"options.renderDistance.extreme",
	"options.renderDistance.ultra",
	"options.renderDistance.max"
};

/*private*/
const char* Options::DIFFICULTY_NAMES[] = {
	"options.difficulty.peaceful",
	"options.difficulty.easy",
	"options.difficulty.normal",
	"options.difficulty.hard"
};

/*private*/
const char* Options::GUI_SCALE[] = {
	"options.guiScale.auto",
	"options.guiScale.small",
	"options.guiScale.normal",
	"options.guiScale.large"
};

// The scale "Auto" picks for a window of this size (in pixels).
float Options::autoGuiScale(int width, int height)
{
	if (width >= 1000) {
#ifdef __APPLE__
		return (width > 2000) ? 8.0f : 4.0f;
#else
		return 4.0f;
#endif
	}
	if (width >= 800) {
#ifdef __APPLE__
		return 4.0f;
#else
		return 3.0f;
#endif
	}
	if (width >= 400)
		return 2.0f;
	return 1.0f;
}

// The largest scale that still leaves a usable GUI (at least 320x200), in 0.5x steps.
// Never below the auto scale, so Auto always stays on the slider.
float Options::maxGuiScale(int width, int height)
{
	float fit = std::min(width / 320.0f, height / 200.0f);
	fit = (float)(int)(fit * 2.0f) / 2.0f;
	return std::max(1.0f, std::max(fit, autoGuiScale(width, height)));
}

float Options::effectiveGuiScale(int setting, int width, int height)
{
	if (setting <= 0)
		return autoGuiScale(width, height);
	float s = setting / 100.0f;
	return std::max(1.0f, std::min(s, maxGuiScale(width, height)));
}

void Options::guiScaleSteps(int width, int height, std::vector<int>& out)
{
	out.clear();
	out.push_back(0);   // auto
	int maxSetting = (int)(maxGuiScale(width, height) * 100.0f + 0.5f);
	for (int v = 100; v <= maxSetting; v += GUI_SCALE_STEP)
		out.push_back(v);
}

std::string Options::guiScaleText(int setting)
{
	if (setting <= 0)
		return I18n::get(GUI_SCALE[0]);
	char buf[16];
	if (setting % 100 == 0)
		snprintf(buf, sizeof(buf), "%dx", setting / 100);
	else
		snprintf(buf, sizeof(buf), "%gx", setting / 100.0f);
	return buf;
}

// Saved values from before the slider (1..3 meant small/normal/large) read as auto.
int Options::sanitizeGuiScale(int setting)
{
	if (setting < 100)
		return 0;
	if (setting > 2000)
		setting = 2000;
	return (setting + GUI_SCALE_STEP / 2) / GUI_SCALE_STEP * GUI_SCALE_STEP;
}

void Options::setSettingsPath(const std::string& path) {
	optionsFile.setSettingsPath(path);
}

std::string Options::getCustomSkinGamePath() {
    // Returns the in-game texture path if a custom skin exists
    const char* homeDir = getenv("HOME");
    if (!homeDir) homeDir = getenv("USERPROFILE");   // Windows
    if (!homeDir) homeDir = ".";
    const std::string homeSkin = std::string(homeDir) + "/.minecraft_skin.png";
    struct stat st;
    if (stat(homeSkin.c_str(), &st) == 0) {
        return homeSkin;
    }
    return "";
}

void Options::update()
{
	StringVector optionStrings = optionsFile.getOptionStrings();
	for (unsigned int i = 0; i < optionStrings.size();) {
		std::string key;
		std::string value;
		const std::string line = Util::stringTrim(optionStrings[i]);
		const std::string::size_type splitPos = line.find(':');
		if (splitPos != std::string::npos) {
			key = Util::stringTrim(line.substr(0, splitPos));
			value = Util::stringTrim(line.substr(splitPos + 1));
			++i;
		} else {
			if (i + 1 >= optionStrings.size()) {
				break;
			}
			key = Util::stringTrim(optionStrings[i]);
			value = Util::stringTrim(optionStrings[i + 1]);
			i += 2;
		}

        //LOGI("reading key: %s (%s)\n", key.c_str(), value.c_str());

		// Audio
		if (key == OptionStrings::Audio_Music) readFloat(value, music);
		if (key == OptionStrings::Audio_Sound) readFloat(value, sound);

		// Multiplayer
		if (key == OptionStrings::Multiplayer_Username) username = value;
		if (key == "game.skinPath") skinPath = value;
		if (key == "account.token") accountToken = value;
		if (key == "account.username") accountUsername = value;
		if (key == "account.uuid") accountUuid = value;
		if (key == "account.cape") capeName = value;
		if (key == "account.backendUrl") backendUrl = value;
		if (key == OptionStrings::Multiplayer_ServerVisible) readBool(value, serverVisible);

		// Controls
        if (key == OptionStrings::Controls_Sensitivity) {
            float sens;
            if (readFloat(value, sens)) {
				if (sens < 0.0f) sens = 0.0f;
				if (sens > 1.0f) sens = 1.0f;
				sensitivity = sens;
            }
        }
		if (key == OptionStrings::Controls_InvertMouse) {
			readBool(value, invertYMouse);
		}
		if (key == OptionStrings::Controls_UseTouchScreen) {
			readBool(value, useTouchScreen);
			if (!minecraft->supportNonTouchScreen()) {
				useTouchScreen = true;
			}
		}
		if (key == OptionStrings::Controls_IsLefthanded) {
			readBool(value, isLeftHanded);
		}
		if (key == OptionStrings::Controls_UseTouchJoypad) {
			readBool(value, isJoyTouchArea);
			if (!minecraft->useTouchscreen())
				isJoyTouchArea = false;
		}
		if (key == OptionStrings::Controls_AutoJump) {
			readBool(value, autoJump);
		}
		if (key == "game.alexSkin") {
			readBool(value, alexSkin);
		}

		// Feedback
		if (key == OptionStrings::Controls_FeedbackVibration)
			readBool(value, destroyVibration);

		// Graphics
		if (key == OptionStrings::Graphics_Fancy) {
			readBool(value, fancyGraphics);
		}
		if (key == OptionStrings::Graphics_AmbientOcclusion) {
			readBool(value, ambientOcclusion);
		}
		if (key == OptionStrings::Graphics_ViewBobbing) {
			readBool(value, bobView);
		}
		if (key == OptionStrings::Graphics_FOV) {
			float fov;
			if (readFloat(value, fov)) {
				if (fov < FOV_MIN_VALUE) fov = FOV_MIN_VALUE;
				if (fov > FOV_MAX_VALUE) fov = FOV_MAX_VALUE;
				fieldOfView = fov;
			}
		}
		if (key == OptionStrings::Graphics_RenderDistance) {
			readInt(value, viewDistance);
			viewDistance &= 7;
		}
		if (key == OptionStrings::Graphics_GuiScale) {
			readInt(value, guiScale);
			guiScale = sanitizeGuiScale(guiScale);
		}
		if (key == OptionStrings::Graphics_VSync) {
			readBool(value, enableVsync);
		}
		if (key == OptionStrings::Graphics_MaxFps) {
			readInt(value, maxFps);
			if (maxFps < 1) maxFps = 1;
			if (maxFps > 240 && maxFps != 999999) maxFps = 999999;
		}
		if (key == OptionStrings::Graphics_LowQuality) {
			bool isLow = false;
			readBool(value, isLow);
			if (isLow) {
				viewDistance = 3;
				fancyGraphics = false;
			}
		}
		// Game
		if (key == OptionStrings::Game_DifficultyLevel) {
			readInt(value, difficulty);
			// Only support peaceful and normal right now
			if (difficulty < Difficulty::PEACEFUL || difficulty > Difficulty::HARD)
				difficulty = Difficulty::NORMAL;
		}
		if (key == OptionStrings::Game_ThirdPerson) {
			readInt(value, thirdPersonView);
		}
		if (key == OptionStrings::Game_HideGui) {
			readBool(value, hideGui);
		}
		// Key bindings
		if (key.compare(0, 4, "key.") == 0) {
			std::vector<KeyBinding> binds = keyBindings();
			for (size_t b = 0; b < binds.size(); ++b)
				if (key == binds[b].mapping->name) readInt(value, binds[b].mapping->key);
		}
	}
	// (saved settings from before the offhand had flying on F too)
	if (keyFly.key == keyOffhand.key) keyFly.key = 'V';
    
#ifdef __APPLE__
//    if (minecraft->isSuperFast()) {
//        viewDistance = (viewDistance>0)? --viewDistance : 0;
//    }
//    LOGI("Is this card super fast?: %d\n", viewDistance);
#endif
    
    //LOGI("Lefty is: %d\n", isLeftHanded);
    Minecraft::useAmbientOcclusion = ambientOcclusion;
}

std::vector<Options::KeyBinding> Options::keyBindings()
{
	struct { KeyMapping* m; const char* label; const char* cat; } list[] = {
		{ &keyUp,           "Walk Forwards",      "Movement" },
		{ &keyLeft,         "Strafe Left",        "Movement" },
		{ &keyDown,         "Walk Backwards",     "Movement" },
		{ &keyRight,        "Strafe Right",       "Movement" },
		{ &keyJump,         "Jump",               "Movement" },
		{ &keySneak,        "Sneak",              "Movement" },
		{ &keySprint,       "Sprint",             "Movement" },
		{ &keyFly,          "Toggle Flying",      "Movement" },
		{ &keyBuild,        "Open Inventory",     "Inventory" },
		{ &keyCraft,        "Open Crafting",      "Inventory" },
		{ &keyDrop,         "Drop Selected Item", "Inventory" },
		{ &keyOffhand,      "Swap Item With Offhand", "Inventory" },
		{ &keyHotbar[0],    "Hotbar Slot 1",      "Inventory" },
		{ &keyHotbar[1],    "Hotbar Slot 2",      "Inventory" },
		{ &keyHotbar[2],    "Hotbar Slot 3",      "Inventory" },
		{ &keyHotbar[3],    "Hotbar Slot 4",      "Inventory" },
		{ &keyHotbar[4],    "Hotbar Slot 5",      "Inventory" },
		{ &keyHotbar[5],    "Hotbar Slot 6",      "Inventory" },
		{ &keyHotbar[6],    "Hotbar Slot 7",      "Inventory" },
		{ &keyHotbar[7],    "Hotbar Slot 8",      "Inventory" },
		{ &keyHotbar[8],    "Hotbar Slot 9",      "Inventory" },
		{ &keyChat,         "Open Chat",          "Multiplayer" },
		{ &keyPlayerList,   "List Players",       "Multiplayer" },
		{ &keyZoom,         "Zoom",               "Miscellaneous" },
		{ &keyPerspective,  "Toggle Perspective", "Miscellaneous" },
		{ &keyMap,          "Open Map",           "Miscellaneous" },
		{ &keyHideGui,      "Hide HUD",           "Miscellaneous" },
		{ &keyScreenshot,   "Take Screenshot",    "Miscellaneous" },
		{ &keyDebug,        "Debug Screen",       "Miscellaneous" },
		{ &keyReleaseMouse, "Release Mouse",      "Miscellaneous" },
	};
	std::vector<KeyBinding> out;
	for (size_t i = 0; i < sizeof(list) / sizeof(list[0]); ++i) {
		KeyBinding b = { list[i].m, list[i].label, list[i].cat };
		out.push_back(b);
	}
	return out;
}

void Options::syncAmbientOcclusion()
{
    Minecraft::useAmbientOcclusion = ambientOcclusion;
    if (minecraft && minecraft->levelRenderer) minecraft->levelRenderer->allChanged();
}

void Options::load()
{
	//try {
	//    if (!optionsFile.exists()) return;
	//    BufferedReader br = /*new*/ BufferedReader(/*new*/ FileReader(optionsFile));
	//    std::string line = "";
	//    while ((line = br.readLine()) != NULL) {
	//        std::string[] cmds = line.split(":");
	//        if (cmds[0].equals("music")) music = readFloat(cmds[1]);
	//        if (cmds[0].equals("sound")) sound = readFloat(cmds[1]);
	//        if (cmds[0].equals("mouseSensitivity")) sensitivity = readFloat(cmds[1]);
	//        if (cmds[0].equals("invertYMouse")) invertYMouse = cmds[1].equals("true");
	//        if (cmds[0].equals("viewDistance")) viewDistance = Integer.parseInt(cmds[1]);
	//        if (cmds[0].equals("guiScale")) guiScale = Integer.parseInt(cmds[1]);
	//        if (cmds[0].equals("bobView")) bobView = cmds[1].equals("true");
	//        if (cmds[0].equals("anaglyph3d")) anaglyph3d = cmds[1].equals("true");
	//        if (cmds[0].equals("limitFramerate")) limitFramerate = cmds[1].equals("true");
	//        if (cmds[0].equals("difficulty")) difficulty = Integer.parseInt(cmds[1]);
	//        if (cmds[0].equals("fancyGraphics")) fancyGraphics = cmds[1].equals("true");
	//        if (cmds[0].equals("ao")) ambientOcclusion = cmds[1].equals("true");
	//        if (cmds[0].equals("skin")) skin = cmds[1];
	//        if (cmds[0].equals("lastServer") && cmds.length >= 2) lastMpIp = cmds[1];

	//        for (int i = 0; i < keyMappings.length; i++) {
	//            if (cmds[0].equals("key_" + keyMappings[i].name)) {
	//                keyMappings[i].key = Integer.parseInt(cmds[1]);
	//            }
	//        }
	//    }
	//    br.close();
	//} catch (Exception e) {
	//    System.out.println("Failed to load options");
	//    e.printStackTrace();
	//}
}

void Options::save()
{
	StringVector stringVec;

	// Audio
	addOptionToSaveOutput(stringVec, OptionStrings::Audio_Music, music);
	addOptionToSaveOutput(stringVec, OptionStrings::Audio_Sound, sound);

	// Game
	addOptionToSaveOutput(stringVec, OptionStrings::Multiplayer_Username, username);
	addOptionToSaveOutput(stringVec, "game.skinPath", skinPath);
	addOptionToSaveOutput(stringVec, "account.token", accountToken);
	addOptionToSaveOutput(stringVec, "account.username", accountUsername);
	addOptionToSaveOutput(stringVec, "account.uuid", accountUuid);
	addOptionToSaveOutput(stringVec, "account.cape", capeName);
	addOptionToSaveOutput(stringVec, "account.backendUrl", backendUrl);
	addOptionToSaveOutput(stringVec, OptionStrings::Multiplayer_ServerVisible, serverVisible);
	addOptionToSaveOutput(stringVec, OptionStrings::Game_DifficultyLevel, difficulty);
	addOptionToSaveOutput(stringVec, OptionStrings::Game_ThirdPerson, thirdPersonView);
	addOptionToSaveOutput(stringVec, OptionStrings::Game_HideGui, hideGui);

	// Input
	addOptionToSaveOutput(stringVec, OptionStrings::Controls_InvertMouse, invertYMouse);
	addOptionToSaveOutput(stringVec, OptionStrings::Controls_Sensitivity, sensitivity);
	addOptionToSaveOutput(stringVec, OptionStrings::Controls_IsLefthanded, isLeftHanded);
	addOptionToSaveOutput(stringVec, OptionStrings::Controls_UseTouchScreen, useTouchScreen);
	addOptionToSaveOutput(stringVec, OptionStrings::Controls_UseTouchJoypad, isJoyTouchArea);
	addOptionToSaveOutput(stringVec, OptionStrings::Controls_FeedbackVibration, destroyVibration);
	addOptionToSaveOutput(stringVec, OptionStrings::Controls_AutoJump, autoJump);
	addOptionToSaveOutput(stringVec, "game.alexSkin", alexSkin);

	// Graphics
	addOptionToSaveOutput(stringVec, OptionStrings::Graphics_Fancy, fancyGraphics);
	addOptionToSaveOutput(stringVec, OptionStrings::Graphics_AmbientOcclusion, ambientOcclusion);
	addOptionToSaveOutput(stringVec, OptionStrings::Graphics_ViewBobbing, bobView);
	addOptionToSaveOutput(stringVec, OptionStrings::Graphics_RenderDistance, viewDistance);
	addOptionToSaveOutput(stringVec, OptionStrings::Graphics_GuiScale, guiScale);
	addOptionToSaveOutput(stringVec, OptionStrings::Graphics_VSync, enableVsync);
	addOptionToSaveOutput(stringVec, OptionStrings::Graphics_MaxFps, maxFps);
	addOptionToSaveOutput(stringVec, OptionStrings::Graphics_FOV, fieldOfView);

	// Key bindings
	{
		std::vector<KeyBinding> binds = keyBindings();
		for (size_t b = 0; b < binds.size(); ++b)
			addOptionToSaveOutput(stringVec, binds[b].mapping->name, binds[b].mapping->key);
	}
// 
// 	static const Option MUSIC;
// 	static const Option SOUND;
// 	static const Option INVERT_MOUSE;
// 	static const Option SENSITIVITY;
// 	static const Option RENDER_DISTANCE;
// 	static const Option VIEW_BOBBING;
// 	static const Option ANAGLYPH;
// 	static const Option LIMIT_FRAMERATE;
// 	static const Option DIFFICULTY;
// 	static const Option GRAPHICS;
// 	static const Option AMBIENT_OCCLUSION;
// 	static const Option GUI_SCALE;
// 
// 	static const Option THIRD_PERSON;
// 	static const Option HIDE_GUI;
	//try {
	//    PrintWriter pw = /*new*/ PrintWriter(/*new*/ FileWriter(optionsFile));

	//    pw.println("music:" + music);
	//    pw.println("sound:" + sound);
	//    pw.println("invertYMouse:" + invertYMouse);
	//    pw.println("mouseSensitivity:" + sensitivity);
	//    pw.println("viewDistance:" + viewDistance);
	//    pw.println("guiScale:" + guiScale);
	//    pw.println("bobView:" + bobView);
	//    pw.println("anaglyph3d:" + anaglyph3d);
	//    pw.println("limitFramerate:" + limitFramerate);
	//    pw.println("difficulty:" + difficulty);
	//    pw.println("fancyGraphics:" + fancyGraphics);
	//    pw.println("ao:" + ambientOcclusion);
	//    pw.println("skin:" + skin);
	//    pw.println("lastServer:" + lastMpIp);

	//    for (int i = 0; i < keyMappings.length; i++) {
	//        pw.println("key_" + keyMappings[i].name + ":" + keyMappings[i].key);
	//    }

	//    pw.close();
	//} catch (Exception e) {
	//    System.out.println("Failed to save options");
	//    e.printStackTrace();
	//}
	optionsFile.save(stringVec);
}
void Options::addOptionToSaveOutput(StringVector& stringVector, std::string name, bool boolValue) {
	std::stringstream ss;
	ss << name << ":" << boolValue;
	stringVector.push_back(ss.str());
}
void Options::addOptionToSaveOutput(StringVector& stringVector, std::string name, float floatValue) {
	std::stringstream ss;
	ss << name << ":" << floatValue;
	stringVector.push_back(ss.str());
}
void Options::addOptionToSaveOutput(StringVector& stringVector, std::string name, int intValue) {
	std::stringstream ss;
	ss << name << ":" << intValue;
	stringVector.push_back(ss.str());
}
void Options::addOptionToSaveOutput(StringVector& stringVector, std::string name, const std::string& value) {
	std::stringstream ss;
	ss << name << ":" << value;
	stringVector.push_back(ss.str());
}

std::string Options::getMessage( const Option* item )
{
	return "Options::getMessage - Not implemented";

	//Language language = Language.getInstance();
	//std::string caption = language.getElement(item.getCaptionId()) + ": ";

	//if (item.isProgress()) {
	//    float progressValue = getProgressValue(item);

	//    if (item == Option.SENSITIVITY) {
	//        if (progressValue == 0) {
	//            return caption + language.getElement("options.sensitivity.min");
	//        }
	//        if (progressValue == 1) {
	//            return caption + language.getElement("options.sensitivity.max");
	//        }
	//        return caption + (int) (progressValue * 200) + "%";
	//    } else {
	//        if (progressValue == 0) {
	//            return caption + language.getElement("options.off");
	//        }
	//        return caption + (int) (progressValue * 100) + "%";
	//    }
	//} else if (item.isBoolean()) {

	//    bool booleanValue = getBooleanValue(item);
	//    if (booleanValue) {
	//        return caption + language.getElement("options.on");
	//    }
	//    return caption + language.getElement("options.off");
	//} else if (item == Option.RENDER_DISTANCE) {
	//    return caption + language.getElement(RENDER_DISTANCE_NAMES[viewDistance]);
	//} else if (item == Option.DIFFICULTY) {
	//    return caption + language.getElement(DIFFICULTY_NAMES[difficulty]);
	//} else if (item == Option.GUI_SCALE) {
	//    return caption + language.getElement(GUI_SCALE[guiScale]);
	//} else if (item == Option.GRAPHICS) {
	//    if (fancyGraphics) {
	//        return caption + language.getElement("options.graphics.fancy");
	//    }
	//    return caption + language.getElement("options.graphics.fast");
	//}

	//return caption;
}

/*static*/
bool Options::readFloat(const std::string& string, float& value) {
	if (string == "true" || string == "YES")  { value = 1; return true; }
	if (string == "false" || string == "NO") { value = 0; return true; }
#ifdef _MSC_VER
	if (sscanf_s(string.c_str(), "%f", &value))
		return true;
#else
	if (sscanf(string.c_str(), "%f", &value))
		return true;
#endif
	return false;
}

/*static*/
bool Options::readInt(const std::string& string, int& value) {
	if (string == "true" || string == "YES")  { value = 1; return true; }
	if (string == "false" || string == "NO") { value = 0; return true; }
#ifdef _MSC_VER
	if (sscanf_s(string.c_str(), "%d", &value))
		return true;
#else
	if (sscanf(string.c_str(), "%d", &value))
		return true;
#endif
	return false;
}

/*static*/
bool Options::readBool(const std::string& string, bool& value) {
	std::string s = Util::stringTrim(string);
	if (s == "true" || s == "1" || s == "YES")  { value = true;  return true; }
	if (s == "false" || s == "0" || s == "NO") { value = false; return true; }
	return false;
}

void Options::notifyOptionUpdate( const Option* option, bool value ) {
	minecraft->optionUpdated(option, value);
}

void Options::notifyOptionUpdate( const Option* option, float value ) {
	minecraft->optionUpdated(option, value);
}

void Options::notifyOptionUpdate( const Option* option, int value ) {
	minecraft->optionUpdated(option, value);
}
