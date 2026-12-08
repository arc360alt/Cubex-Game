#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__InBedScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__InBedScreen_H__

#include "../Screen.h"
class Button;

class InBedScreen: public Screen
{
public:
	InBedScreen();

	virtual ~InBedScreen();

	void init();

	void setupPositions();

	void render(int xm, int ym, float a);

	void buttonClicked(Button* button);

private:
	Button* bWakeUp;
};

// In bed on PC, as Java: the chat (type and Enter to send, you stay in bed)
// and a Leave Bed button; Escape leaves the bed too.
#include "ChatScreen.h"

class JavaInBedScreen : public ChatScreen
{
public:
	JavaInBedScreen();
	virtual ~JavaInBedScreen();

	void init();
	void setupPositions();
	void render(int xm, int ym, float a);
	bool handleBackEvent(bool isDown);
	void keyPressed(int eventKey);
	void buttonClicked(Button* button);

private:
	void wakeUp();
	Button* bLeave;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__InBedScreen_H__*/
