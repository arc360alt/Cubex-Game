#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaAchievementsScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaAchievementsScreen_H__

// The achievements, as old Java Edition showed them: a window with a map of
// them you drag about, one tab per dimension (the Overworld on dirt, the
// Nether on netherrack, the End on end stone), lines to the ones each
// needs, and what each is when you point at it. (Game Menu > Achievements)

#include "../Screen.h"
#include <string>

class Button;

class JavaAchievementsScreen : public Screen
{
public:
	JavaAchievementsScreen();
	virtual ~JavaAchievementsScreen();

	void init();
	void setupPositions();
	void render(int xm, int ym, float a);
	void tick();
	bool handleBackEvent(bool isDown);

protected:
	void buttonClicked(Button* button);
	void mouseClicked(int x, int y, int buttonNum);
	void mouseReleased(int x, int y, int buttonNum);
	void keyPressed(int key);

private:
	void setTab(int t);
	void clampView();
	void tabRect(int t, int& x0, int& y0, int& x1, int& y1) const;
	void drawFrame(int x, int y, int state);
	void drawTooltip(int index, int x, int y);
	int achievementAt(int xm, int ym) const;
	bool insideMap(int x, int y) const;

	void back();
	Button* bDone;
	int tab;
	int panelX, panelY, panelW, panelH;   // the window
	int mapX, mapY, mapW, mapH;           // the map inside it
	float viewX, viewY;                   // the map's top-left, in map pixels
	bool dragging;
	int lastXm, lastYm;
	int ticks;

	static int lastTab;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaAchievementsScreen_H__*/
