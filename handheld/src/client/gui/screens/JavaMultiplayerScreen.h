#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaMultiplayerScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaMultiplayerScreen_H__

// "Play Multiplayer" on PC builds, laid out like Java Edition's: your saved
// servers (kept in servers.txt, pinged so you can see which are up), then
// the games found on your local network, and Join Server / Direct Connection
// / Add Server / Edit / Delete / Refresh / Back underneath.
// Phones and tablets keep Touch::JoinGameScreen.

#include "JavaScreen.h"
#include "ConfirmScreen.h"
#include "../components/Button.h"
#include "../components/TextBox.h"
#include "../../../network/RakNetInstance.h"
#include <string>
#include <vector>

// A server in the saved list.
struct SavedServer
{
	std::string name;
	std::string address;   // "host" or "host:port", as typed

	// filled in as we go
	std::string ip;        // address resolved to an IP ("" until it is)
	int port;
	int lastResolveMs;
	int firstPingMs;

	SavedServer() : port(19132), lastResolveMs(-100000), firstPingMs(0) {}

	static std::vector<SavedServer> load(Minecraft* minecraft);
	static void save(Minecraft* minecraft, const std::vector<SavedServer>& servers);
	// "host:port" -> host, port (19132 when there's no port)
	static void splitAddress(const std::string& address, std::string& host, int& port);
};

class JavaMultiplayerScreen : public JavaScreen
{
public:
	JavaMultiplayerScreen();
	virtual ~JavaMultiplayerScreen();

	void init();
	void setupPositions();
	void tick();
	void render(int xm, int ym, float a);
	bool handleBackEvent(bool isDown);
	bool isInGameScreen() { return false; }

protected:
	void buttonClicked(Button* button);
	void mouseClicked(int x, int y, int buttonNum);
	void keyPressed(int key);

private:
	struct Row {
		int saved;   // index into servers, or -1
		int lan;     // index into lanServers, or -1
		bool header; // the "Scanning for games on your local network" line
	};

	void rebuildRows();
	void pingSaved();
	const PingedCompatibleServer* statusOf(const SavedServer& s) const;
	void join();
	void select(int row);
	void updateButtons();
	int rowAt(int x, int y) const;
	void clampScroll();
	int contentHeight() const;

	bool compact() const { return height < 220; }
	int listTop() const { return compact() ? 22 : 32; }
	int listBottom() const { return height - (compact() ? 50 : 64); }
	int rowWidth() const { return width - 30 < 305 ? width - 30 : 305; }
	int rowLeft() const { return width / 2 - rowWidth() / 2; }

	Button* bJoin;
	Button* bDirect;
	Button* bAdd;
	Button* bEdit;
	Button* bDelete;
	Button* bRefresh;
	Button* bBack;

	std::vector<SavedServer> servers;
	ServerList lanServers;
	std::vector<Row> rows;
	int selected;    // index into rows, or -1
	float scroll;
	int lastPingMs;
	int lastClickRow, lastClickTime;
	bool joining;
};

// Add Server / Edit Server Info: a name and an address.
class JavaEditServerScreen : public JavaScreen
{
public:
	JavaEditServerScreen(int index);   // -1: a new server
	virtual ~JavaEditServerScreen();
	void init();
	void setupPositions();
	void render(int xm, int ym, float a);
	bool handleBackEvent(bool isDown);
protected:
	void buttonClicked(Button* button);
	void mouseClicked(int x, int y, int buttonNum);
	void keyPressed(int key);
	void keyboardNewChar(char c);
private:
	void done();
	void back();
	int index;
	TextBox* tbName;
	TextBox* tbAddress;
	Button* bDone;
	Button* bCancel;
};

// Direct Connection: join an address without saving it.
class JavaDirectConnectScreen : public JavaScreen
{
public:
	JavaDirectConnectScreen();
	virtual ~JavaDirectConnectScreen();
	void init();
	void setupPositions();
	void render(int xm, int ym, float a);
	bool handleBackEvent(bool isDown);
protected:
	void buttonClicked(Button* button);
	void keyPressed(int key);
	void keyboardNewChar(char c);
private:
	void join();
	void back();
	TextBox* tbAddress;
	Button* bJoin;
	Button* bCancel;
	std::string error;
};

// "Are you sure you want to remove this server?"
class JavaDeleteServerScreen : public ConfirmScreen
{
public:
	JavaDeleteServerScreen(int index, const std::string& name);
protected:
	void postResult(bool isOk);
private:
	int index;
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaMultiplayerScreen_H__*/
