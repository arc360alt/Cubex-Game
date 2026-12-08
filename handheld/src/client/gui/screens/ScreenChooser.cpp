#include "ScreenChooser.h"
#include "StartMenuScreen.h"
#include "SelectWorldScreen.h"
#include "JoinGameScreen.h"
#include "PauseScreen.h"
#include "RenameMPLevelScreen.h"
#include "IngameBlockSelectionScreen.h"
#include "touch/TouchStartMenuScreen.h"
#include "touch/TouchSelectWorldScreen.h"
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
#include "WorldSelectScreen.h"
#include "JavaTitleScreen.h"
#include "JavaMultiplayerScreen.h"
#include "JavaInventoryScreen.h"
#include "JavaPauseScreen.h"
#include "JavaCreativeScreen.h"
#endif
#include "touch/TouchJoinGameScreen.h"
#include "touch/TouchIngameBlockSelectionScreen.h"
#include "touch/CreativeInventoryScreen.h"

#include "../../Minecraft.h"

Screen* ScreenChooser::createScreen( ScreenId id )
{
	Screen* screen = NULL;

	// On macOS always use the touchscreen UI variant for screens (nicer look),
	// while keeping useTouchscreen() = false so the renderer uses crosshair picking.
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
	if (true) {
#else
	if (_mc->useTouchscreen()) {
#endif
		switch (id) {
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
		// PC: Java Edition's menus. Phones and tablets keep the touch ones.
		case SCREEN_STARTMENU:	screen = new JavaTitleScreen();	break;
		case SCREEN_SELECTWORLD:screen = new WorldSelectScreen();break;
		case SCREEN_JOINGAME:	screen = new JavaMultiplayerScreen();	break;
#else
		case SCREEN_STARTMENU:	screen = new Touch::StartMenuScreen();	break;
		case SCREEN_SELECTWORLD:screen = new Touch::SelectWorldScreen();break;
		case SCREEN_JOINGAME:	screen = new Touch::JoinGameScreen();	break;
#endif
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
		case SCREEN_PAUSE:
		case SCREEN_PAUSEPREV:	screen = new JavaPauseScreen();	 break;
#else
		case SCREEN_PAUSE:	    screen = new PauseScreen(false); break;
		case SCREEN_PAUSEPREV:	screen = new PauseScreen(true);	 break;
#endif
		case SCREEN_BLOCKSELECTION:
			// Creative mode gets its own standalone item-picker screen (own
			// catalog, own render path) instead of the survival "more items"
			// list - see CreativeInventoryScreen.h for why.
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
			// PC: Java's inventory in survival, Java's creative inventory in creative
			if (!_mc->isCreativeMode()) { screen = new JavaInventoryScreen(); break; }
			screen = new JavaCreativeScreen(); break;
#endif
			screen = _mc->isCreativeMode() ? (Screen*)new Touch::CreativeInventoryScreen() : (Screen*)new Touch::IngameBlockSelectionScreen();
			break;

		case SCREEN_NONE:
		default:
			// Do nothing
			break;
		}
	} else {
		switch (id) {
		case SCREEN_STARTMENU:	screen = new StartMenuScreen();  break;
		case SCREEN_SELECTWORLD:screen = new SelectWorldScreen();break;
		case SCREEN_JOINGAME:	screen = new JoinGameScreen();   break;
#if defined(MACOS) || defined(LINUX) || defined(WIN32)
		case SCREEN_PAUSE:
		case SCREEN_PAUSEPREV:	screen = new JavaPauseScreen();	 break;
#else
		case SCREEN_PAUSE:	    screen = new PauseScreen(false); break;
		case SCREEN_PAUSEPREV:	screen = new PauseScreen(true);	 break;
#endif
		case SCREEN_BLOCKSELECTION:	screen = new IngameBlockSelectionScreen();	break;

		case SCREEN_NONE:
		default:
			// Do nothing
			break;
		}
	}
	return screen;
}

Screen* ScreenChooser::setScreen(ScreenId id)
{
	Screen* screen = createScreen(id);
	_mc->setScreen(screen);
	return screen;
}
