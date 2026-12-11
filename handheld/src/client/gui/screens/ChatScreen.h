#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__ChatScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__ChatScreen_H__

#include "../Screen.h"
#include <string>
#include <vector>

class TextBox;

class ChatScreen: public Screen
{
	typedef Screen super;
public:
	ChatScreen();
	virtual ~ChatScreen();

	void init();
	void setupPositions();
	void tick();

	void render(int xm, int ym, float a);
	bool handleBackEvent(bool isDown);
	bool isPauseScreen() { return false; }
	bool shouldSaveOnOpen() { return false; }
	void keyPressed(int eventKey);
	void keyboardNewChar(char inputChar);
	void mouseClicked(int x, int y, int buttonNum);

	void buttonClicked(Button* button) {};

protected:
	// close: back to the game afterwards (the in-bed chat stays open)
	void sendMessage(bool close = true);

	TextBox* textBox;
	int caretTick;

private:
	void complete();          // Tab: the command or player name being typed
	int historyPos;           // Up/Down: -1 = what you're typing
	std::string typed;        // (kept while you look back)
	std::vector<std::string> matches;   // Tab's choices, cycled
	int matchIndex;
	std::string completeBase; // the text before the word being completed
	static std::vector<std::string> sent;   // what you've sent, oldest first
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__ChatScreen_H__*/
