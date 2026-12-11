#include "JavaMultiplayerScreen.h"
#include "ProgressScreen.h"
#include "ScreenChooser.h"
#include "../../renderer/Tesselator.h"
#include "../../renderer/Textures.h"
#include "../../../platform/time.h"
#include "../../../platform/input/Keyboard.h"
#include "../../../platform/input/Mouse.h"
#include "../../../util/Mth.h"
#include "../../../util/StringUtils.h"
#include "../../../raknet/GetTime.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>

static const int ITEM_HEIGHT = 36;
static const int DARK_RED = (int)0xffaa0000;
static const int PING_EVERY_MS = 2000;
static const int ONLINE_IF_SEEN_WITHIN_MS = 5000;

//
// The saved server list (servers.txt, next to options.txt)
//
static std::string serversFile(Minecraft* minecraft)
{
#if defined(MACOS) || defined(LINUX)
	if (!minecraft->externalStoragePath.empty())
		return minecraft->externalStoragePath + "servers.txt";
#endif
	return "servers.txt";
}

static std::string clean(const std::string& s)
{
	std::string out;
	for (size_t i = 0; i < s.size(); ++i)
		if (s[i] != '\t' && s[i] != '\n' && s[i] != '\r') out += s[i];
	return Util::stringTrim(out);
}

std::vector<SavedServer> SavedServer::load(Minecraft* minecraft)
{
	std::vector<SavedServer> out;
	std::ifstream in(serversFile(minecraft).c_str());
	std::string line;
	while (std::getline(in, line)) {
		if (!line.empty() && line[line.size() - 1] == '\r') line.erase(line.size() - 1);
		size_t tab = line.find('\t');
		if (tab == std::string::npos) continue;
		SavedServer s;
		s.name = line.substr(0, tab);
		s.address = line.substr(tab + 1);
		if (!s.address.empty()) out.push_back(s);
	}
	return out;
}

void SavedServer::save(Minecraft* minecraft, const std::vector<SavedServer>& servers)
{
	std::ofstream out(serversFile(minecraft).c_str(), std::ios::trunc);
	for (size_t i = 0; i < servers.size(); ++i)
		out << clean(servers[i].name) << '\t' << clean(servers[i].address) << '\n';
}

void SavedServer::splitAddress(const std::string& address, std::string& host, int& port)
{
	std::string a = Util::stringTrim(address);
	port = 19132;
	size_t colon = a.rfind(':');
	if (colon != std::string::npos && a.find(':') == colon) {   // (one colon: host:port)
		int p = atoi(a.substr(colon + 1).c_str());
		if (p > 0 && p < 65536) port = p;
		host = a.substr(0, colon);
	} else {
		host = a;
	}
}

// Join an address now; false if it can't be looked up.
static bool joinAddress(Minecraft* minecraft, const std::string& address)
{
	std::string host;
	int port;
	SavedServer::splitAddress(address, host, port);
	if (host.empty()) return false;
	PingedCompatibleServer server;
	if (!server.address.FromStringExplicitPort(host.c_str(), (unsigned short)port)) return false;
	server.name = host.c_str();
	server.lastSeenTime = 0;
	server.latencyMs = 0;
	server.isSpecial = false;
	minecraft->joinMultiplayer(server);
	minecraft->setScreen(new ProgressScreen());
	return true;
}

static void backToMultiplayer(Minecraft* minecraft)
{
	minecraft->screenChooser.setScreen(SCREEN_JOINGAME);
}

//
// Play Multiplayer
//
JavaMultiplayerScreen::JavaMultiplayerScreen()
:	bJoin(0), bDirect(0), bAdd(0), bEdit(0), bDelete(0), bRefresh(0), bBack(0),
	selected(-1), scroll(0), lastPingMs(-100000), lastClickRow(-1), lastClickTime(0), joining(false)
{
}

JavaMultiplayerScreen::~JavaMultiplayerScreen()
{
	delete bJoin;
	delete bDirect;
	delete bAdd;
	delete bEdit;
	delete bDelete;
	delete bRefresh;
	delete bBack;
}

void JavaMultiplayerScreen::init()
{
	bJoin    = new Button(1, "Join Server");
	bDirect  = new Button(2, "Direct Connection");
	bAdd     = new Button(3, "Add Server");
	bEdit    = new Button(4, "Edit");
	bDelete  = new Button(5, "Delete");
	bRefresh = new Button(6, "Refresh");
	bBack    = new Button(7, "Back");
	buttons.push_back(bJoin);
	buttons.push_back(bDirect);
	buttons.push_back(bAdd);
	buttons.push_back(bEdit);
	buttons.push_back(bDelete);
	buttons.push_back(bRefresh);
	buttons.push_back(bBack);

	// look for games on the local network while we're here
	if (!minecraft->isLookingForMultiplayer)
		minecraft->locateMultiplayer();

	servers = SavedServer::load(minecraft);
	rebuildRows();
	if (!servers.empty()) selected = 0;
	pingSaved();
	updateButtons();
}

void JavaMultiplayerScreen::setupPositions()
{
	const int btnH = compact() ? 18 : 20;
	const int total = Mth::Min(308, width - 8);
	const int left = width / 2 - total / 2;
	const int third = (total - 8) / 3;
	const int quarter = (total - 12) / 4;
	const int row2 = height - btnH - 6;
	const int row1 = row2 - btnH - 4;

	struct { Button* b; int x, y, w; } layout[] = {
		{ bJoin,    left,                         row1, third },
		{ bDirect,  left + third + 4,             row1, third },
		{ bAdd,     left + total - third,         row1, third },
		{ bEdit,    left,                         row2, quarter },
		{ bDelete,  left + (quarter + 4),         row2, quarter },
		{ bRefresh, left + 2 * (quarter + 4),     row2, quarter },
		{ bBack,    left + total - quarter,       row2, quarter },
	};
	for (size_t i = 0; i < sizeof(layout) / sizeof(layout[0]); ++i) {
		layout[i].b->x = layout[i].x;
		layout[i].b->y = layout[i].y;
		layout[i].b->width = layout[i].w;
		layout[i].b->height = btnH;
	}
	clampScroll();
}

const PingedCompatibleServer* JavaMultiplayerScreen::statusOf(const SavedServer& s) const
{
	if (s.ip.empty()) return NULL;
	const ServerList& list = minecraft->raknetInstance->getServerList();
	for (size_t i = 0; i < list.size(); ++i)
		if (list[i].address.GetPort() == s.port && std::string(list[i].address.ToString(false)) == s.ip)
			return &list[i];
	return NULL;
}

// Ping every saved server (looking up host names first, now and then).
void JavaMultiplayerScreen::pingSaved()
{
	const int now = getTimeMs();
	lastPingMs = now;
	for (size_t i = 0; i < servers.size(); ++i) {
		SavedServer& s = servers[i];
		if (s.firstPingMs == 0) s.firstPingMs = now;
		std::string host;
		SavedServer::splitAddress(s.address, host, s.port);
		if (s.ip.empty() && now - s.lastResolveMs > 10000) {
			s.lastResolveMs = now;
			RakNet::SystemAddress a;
			if (!host.empty() && a.FromStringExplicitPort(host.c_str(), (unsigned short)s.port))
				s.ip = a.ToString(false);
		}
		if (!s.ip.empty())
			minecraft->raknetInstance->pingServer(s.ip.c_str(), s.port);
	}
}

// The list: saved servers, then the LAN header and the LAN games (those that
// aren't saved servers answering our pings).
void JavaMultiplayerScreen::rebuildRows()
{
	int keepSaved = -1;
	std::string keepLan;
	if (selected >= 0 && selected < (int)rows.size()) {
		keepSaved = rows[selected].saved;
		if (rows[selected].lan >= 0) keepLan = lanServers[rows[selected].lan].address.ToString(true);
	}

	lanServers.clear();
	const ServerList& list = minecraft->raknetInstance->getServerList();
	const RakNet::TimeMS now = RakNet::GetTimeMS();
	for (size_t i = 0; i < list.size(); ++i) {
		if (now - list[i].lastSeenTime > (RakNet::TimeMS)ONLINE_IF_SEEN_WITHIN_MS) continue;
		bool isSaved = false;
		for (size_t j = 0; j < servers.size(); ++j)
			if (!servers[j].ip.empty() && list[i].address.GetPort() == servers[j].port
					&& std::string(list[i].address.ToString(false)) == servers[j].ip)
				isSaved = true;
		if (!isSaved) lanServers.push_back(list[i]);
	}

	rows.clear();
	for (size_t i = 0; i < servers.size(); ++i) { Row r = { (int)i, -1, false }; rows.push_back(r); }
	{ Row r = { -1, -1, true }; rows.push_back(r); }
	for (size_t i = 0; i < lanServers.size(); ++i) { Row r = { -1, (int)i, false }; rows.push_back(r); }

	selected = -1;
	for (size_t i = 0; i < rows.size(); ++i) {
		if (keepSaved >= 0 && rows[i].saved == keepSaved) selected = (int)i;
		if (!keepLan.empty() && rows[i].lan >= 0 && keepLan == lanServers[rows[i].lan].address.ToString(true)) selected = (int)i;
	}
	clampScroll();
}

void JavaMultiplayerScreen::updateButtons()
{
	const bool has = selected >= 0 && selected < (int)rows.size() && !rows[selected].header;
	const bool isSaved = has && rows[selected].saved >= 0;
	bJoin->active = has && !joining;
	bEdit->active = isSaved;
	bDelete->active = isSaved;
}

void JavaMultiplayerScreen::tick()
{
	if (getTimeMs() - lastPingMs > PING_EVERY_MS) pingSaved();
	rebuildRows();
	updateButtons();
}

int JavaMultiplayerScreen::contentHeight() const
{
	return (int)rows.size() * ITEM_HEIGHT + 4;
}

void JavaMultiplayerScreen::clampScroll()
{
	int maxScroll = contentHeight() - (listBottom() - listTop());
	if (scroll > maxScroll) scroll = (float)maxScroll;
	if (scroll < 0) scroll = 0;
}

int JavaMultiplayerScreen::rowAt(int x, int y) const
{
	if (x < rowLeft() || x >= rowLeft() + rowWidth() || y < listTop() || y >= listBottom()) return -1;
	int local = y - listTop() + (int)scroll - 4;
	if (local < 0) return -1;
	int row = local / ITEM_HEIGHT;
	return row < (int)rows.size() ? row : -1;
}

void JavaMultiplayerScreen::select(int row)
{
	if (row < 0 || row >= (int)rows.size() || rows[row].header) return;
	selected = row;
	const int top = row * ITEM_HEIGHT + 4;
	const int viewH = listBottom() - listTop();
	if (top - 4 < scroll) scroll = (float)(top - 4);
	if (top + ITEM_HEIGHT > scroll + viewH) scroll = (float)(top + ITEM_HEIGHT - viewH);
	clampScroll();
	updateButtons();
}

void JavaMultiplayerScreen::join()
{
	if (joining || selected < 0 || selected >= (int)rows.size()) return;
	const Row& r = rows[selected];
	if (r.lan >= 0) {
		joining = true;
		PingedCompatibleServer s = lanServers[r.lan];
		minecraft->joinMultiplayer(s);
		minecraft->setScreen(new ProgressScreen());
	} else if (r.saved >= 0) {
		joining = joinAddress(minecraft, servers[r.saved].address);
	}
}

void JavaMultiplayerScreen::render(int xm, int ym, float a)
{
	renderBackground();
	glEnable2(GL_BLEND);

	const int top = listTop(), bottom = listBottom();
	if (ym >= top && ym < bottom) {
		float s = Mouse::consumeScrollY();
		if (s != 0) { scroll -= s * (ITEM_HEIGHT / 2); clampScroll(); }
	}

	renderListArea(top, bottom);
	beginClip(top, bottom);

	Font* font = minecraft->font;
	const int left = rowLeft(), right = rowLeft() + rowWidth();
	const int now = getTimeMs();
	for (int i = 0; i < (int)rows.size(); ++i) {
		const int y = top + 4 + i * ITEM_HEIGHT - (int)scroll;
		if (y + ITEM_HEIGHT < top || y > bottom) continue;
		const Row& r = rows[i];

		if (r.header) {
			// Java: "Scanning for games on your local network" over a little spinner
			drawCenteredString(font, "Scanning for games on your local network", width / 2, y + 8, WHITE);
			static const char* spin[] = { "O o o", "o O o", "o o O", "o O o" };
			drawCenteredString(font, spin[(now / 300) % 4], width / 2, y + 20, DARK_GRAY);
			continue;
		}

		if (i == selected) {
			fill(left - 2, y - 2, right + 2, y + ITEM_HEIGHT - 2, DARK_GRAY);
			fill(left - 1, y - 1, right + 1, y + ITEM_HEIGHT - 3, 0xff000000);
		}

		// icon
		const int ix = left + 1, iy = y + 1;
		minecraft->textures->loadAndBindTexture("gui/default_world.png");
		glColor4f2(1, 1, 1, 1);
		Tesselator& t = Tesselator::instance;
		t.begin();
		t.vertexUV((float)ix,        (float)iy,        blitOffset, 0.125f, 0.0f);
		t.vertexUV((float)ix,        (float)(iy + 32), blitOffset, 0.125f, 1.0f);
		t.vertexUV((float)(ix + 32), (float)(iy + 32), blitOffset, 0.875f, 1.0f);
		t.vertexUV((float)(ix + 32), (float)iy,        blitOffset, 0.875f, 0.0f);
		t.draw();

		const int tx = ix + 35;
		const int textW = right - tx - 16;
		if (r.saved >= 0) {
			const SavedServer& s = servers[r.saved];
			const PingedCompatibleServer* st = statusOf(s);
			const bool online = st && RakNet::GetTimeMS() - st->lastSeenTime < (RakNet::TimeMS)ONLINE_IF_SEEN_WITHIN_MS;
			font->draw(fitText(font, s.name, textW), (float)tx, (float)(y + 1), WHITE);
			if (online) {
				std::string motd = st->name.C_String();
				font->draw(fitText(font, motd.empty() ? s.address : motd, textW), (float)tx, (float)(y + 12), GRAY);
				renderPingBars(right - 12, y + 1, st->latencyMs);
				renderPlayerCount(font, right - 15, y + 1, st->players, st->maxPlayers);
			} else if (now - s.firstPingMs < 3000 && !s.ip.empty()) {
				font->draw("Pinging...", (float)tx, (float)(y + 12), DARK_GRAY);
			} else {
				font->draw(fitText(font, s.ip.empty() ? "Can't resolve hostname" : "Can't connect to server", textW),
					(float)tx, (float)(y + 12), DARK_RED);
				renderPingBars(right - 12, y + 1, -1);
			}
			font->draw(fitText(font, s.address, textW), (float)tx, (float)(y + 23), DARK_GRAY);
		} else {
			const PingedCompatibleServer& s = lanServers[r.lan];
			font->draw("LAN World", (float)tx, (float)(y + 1), WHITE);
			font->draw(fitText(font, s.name.C_String(), textW), (float)tx, (float)(y + 12), GRAY);
			font->draw(fitText(font, s.address.ToString(true), textW), (float)tx, (float)(y + 23), DARK_GRAY);
			renderPingBars(right - 12, y + 1, s.latencyMs);
			renderPlayerCount(font, right - 15, y + 1, s.players, s.maxPlayers);
		}
	}
	endClip();
	renderScrollbar(right + 6, top, bottom, contentHeight(), scroll);

	drawCenteredString(font, "Play Multiplayer", width / 2, compact() ? 7 : 12, WHITE);
	Screen::render(xm, ym, a);
	glDisable2(GL_BLEND);
}

void JavaMultiplayerScreen::mouseClicked(int x, int y, int buttonNum)
{
	if (buttonNum == MouseAction::ACTION_LEFT) {
		int row = rowAt(x, y);
		if (row >= 0 && !rows[row].header) {
			const int now = getTimeMs();
			const bool doubleClick = row == lastClickRow && now - lastClickTime < 250;
			select(row);
			lastClickRow = row;
			lastClickTime = now;
			if (doubleClick) join();
			return;
		}
	}
	Screen::mouseClicked(x, y, buttonNum);
}

void JavaMultiplayerScreen::buttonClicked(Button* button)
{
	if (button == bJoin) {
		join();
	} else if (button == bDirect) {
		minecraft->setScreen(new JavaDirectConnectScreen());
	} else if (button == bAdd) {
		minecraft->setScreen(new JavaEditServerScreen(-1));
	} else if (button == bEdit && selected >= 0 && rows[selected].saved >= 0) {
		minecraft->setScreen(new JavaEditServerScreen(rows[selected].saved));
	} else if (button == bDelete && selected >= 0 && rows[selected].saved >= 0) {
		const SavedServer& s = servers[rows[selected].saved];
		minecraft->setScreen(new JavaDeleteServerScreen(rows[selected].saved, s.name));
	} else if (button == bRefresh) {
		minecraft->raknetInstance->clearServerList();
		for (size_t i = 0; i < servers.size(); ++i) {
			servers[i].ip.clear();
			servers[i].lastResolveMs = -100000;
			servers[i].firstPingMs = 0;
		}
		pingSaved();
	} else if (button == bBack) {
		handleBackEvent(false);
	}
}

void JavaMultiplayerScreen::keyPressed(int key)
{
	if (key == Keyboard::KEY_ESCAPE) { handleBackEvent(false); return; }
	if (key == Keyboard::KEY_RETURN) { join(); return; }
	if (key == Keyboard::KEY_UP || key == Keyboard::KEY_DOWN) {
		const int dir = key == Keyboard::KEY_UP ? -1 : 1;
		int r = selected < 0 ? (dir > 0 ? -1 : (int)rows.size()) : selected;
		for (r += dir; r >= 0 && r < (int)rows.size(); r += dir)
			if (!rows[r].header) { select(r); break; }
	}
}

bool JavaMultiplayerScreen::handleBackEvent(bool isDown)
{
	if (!isDown) {
		minecraft->cancelLocateMultiplayer();
		minecraft->screenChooser.setScreen(SCREEN_STARTMENU);
	}
	return true;
}

//
// Add Server / Edit Server Info
//
JavaEditServerScreen::JavaEditServerScreen(int index)
:	index(index), tbName(0), tbAddress(0), bDone(0), bCancel(0)
{
}

JavaEditServerScreen::~JavaEditServerScreen()
{
	delete tbName;
	delete tbAddress;
	delete bDone;
	delete bCancel;
}

void JavaEditServerScreen::init()
{
	std::string name = "Cubex Server", address;
	std::vector<SavedServer> servers = SavedServer::load(minecraft);
	if (index >= 0 && index < (int)servers.size()) {
		name = servers[index].name;
		address = servers[index].address;
	}
	tbName = new TextBox(1, name);
	tbName->h = 20;
	tbAddress = new TextBox(2, address);
	tbAddress->h = 20;
	(index < 0 ? tbAddress : tbName)->setFocus(minecraft);
	bDone = new Button(3, "Done");
	bCancel = new Button(4, "Cancel");
	buttons.push_back(bDone);
	buttons.push_back(bCancel);
}

void JavaEditServerScreen::setupPositions()
{
	const int top = height < 220 ? 32 : 66;
	const int w = Mth::Min(200, width - 20);
	tbName->x = width / 2 - w / 2;    tbName->y = top;         tbName->w = w;
	tbAddress->x = width / 2 - w / 2; tbAddress->y = top + 40; tbAddress->w = w;
	bDone->x = width / 2 - w / 2;   bDone->y = Mth::Min(top + 80, height - 48);   bDone->width = w;   bDone->height = 20;
	bCancel->x = width / 2 - w / 2; bCancel->y = bDone->y + 24;                    bCancel->width = w; bCancel->height = 20;
}

void JavaEditServerScreen::render(int xm, int ym, float a)
{
	renderBackground();
	glEnable2(GL_BLEND);
	drawCenteredString(minecraft->font, "Edit Server Info", width / 2, height < 220 ? 8 : 17, WHITE);
	drawString(minecraft->font, "Server Name", tbName->x, tbName->y - 11, GRAY);
	drawString(minecraft->font, "Server Address", tbAddress->x, tbAddress->y - 11, GRAY);
	tbName->render(minecraft, xm, ym);
	tbAddress->render(minecraft, xm, ym);
	bDone->active = !Util::stringTrim(tbAddress->text).empty();
	Screen::render(xm, ym, a);
	glDisable2(GL_BLEND);
}

void JavaEditServerScreen::done()
{
	std::string address = Util::stringTrim(tbAddress->text);
	if (address.empty()) return;
	std::string name = Util::stringTrim(tbName->text);
	if (name.empty()) name = "Cubex Server";

	std::vector<SavedServer> servers = SavedServer::load(minecraft);
	SavedServer s;
	s.name = name;
	s.address = address;
	if (index >= 0 && index < (int)servers.size()) servers[index] = s;
	else servers.push_back(s);
	SavedServer::save(minecraft, servers);
	back();
}

void JavaEditServerScreen::back()
{
	tbName->loseFocus(minecraft);
	tbAddress->loseFocus(minecraft);
	backToMultiplayer(minecraft);
}

void JavaEditServerScreen::buttonClicked(Button* button)
{
	if (button == bDone) done();
	else if (button == bCancel) back();
}

void JavaEditServerScreen::mouseClicked(int x, int y, int buttonNum)
{
	if (buttonNum == MouseAction::ACTION_LEFT) {
		TextBox* boxes[] = { tbName, tbAddress };
		for (int i = 0; i < 2; ++i) {
			TextBox* b = boxes[i];
			if (x >= b->x && x < b->x + b->w && y >= b->y && y < b->y + b->h) {
				boxes[1 - i]->loseFocus(minecraft);
				b->setFocus(minecraft);
			}
		}
	}
	Screen::mouseClicked(x, y, buttonNum);
}

void JavaEditServerScreen::keyPressed(int key)
{
	if (key == Keyboard::KEY_ESCAPE) { back(); return; }
	if (key == Keyboard::KEY_RETURN) { done(); return; }
	if (key == 9) {   // Tab: the other box
		bool nameFocused = tbName->focused;
		(nameFocused ? tbName : tbAddress)->loseFocus(minecraft);
		(nameFocused ? tbAddress : tbName)->setFocus(minecraft);
		return;
	}
	if (tbName->focused && tbName->handleEditKey(key)) return;
	if (tbAddress->focused && tbAddress->handleEditKey(key)) return;
}

void JavaEditServerScreen::keyboardNewChar(char c)
{
	if (c < 32 || c >= 127) return;
	if (tbName->focused) tbName->insertChar(c, 64);
	else if (tbAddress->focused) tbAddress->insertChar(c, 128);
}

bool JavaEditServerScreen::handleBackEvent(bool isDown)
{
	if (!isDown) back();
	return true;
}

//
// Direct Connection
//
static std::string lastDirectAddress;   // (Java remembers it too)

JavaDirectConnectScreen::JavaDirectConnectScreen()
:	tbAddress(0), bJoin(0), bCancel(0)
{
}

JavaDirectConnectScreen::~JavaDirectConnectScreen()
{
	delete tbAddress;
	delete bJoin;
	delete bCancel;
}

void JavaDirectConnectScreen::init()
{
	tbAddress = new TextBox(1, lastDirectAddress);
	tbAddress->h = 20;
	tbAddress->setFocus(minecraft);
	bJoin = new Button(2, "Join Server");
	bCancel = new Button(3, "Cancel");
	buttons.push_back(bJoin);
	buttons.push_back(bCancel);
}

void JavaDirectConnectScreen::setupPositions()
{
	const int top = height < 220 ? 40 : 116;
	const int w = Mth::Min(200, width - 20);
	tbAddress->x = width / 2 - w / 2; tbAddress->y = top; tbAddress->w = w;
	bJoin->x = width / 2 - w / 2;   bJoin->y = Mth::Min(top + 40, height - 48);  bJoin->width = w;   bJoin->height = 20;
	bCancel->x = width / 2 - w / 2; bCancel->y = bJoin->y + 24;                   bCancel->width = w; bCancel->height = 20;
}

void JavaDirectConnectScreen::render(int xm, int ym, float a)
{
	renderBackground();
	glEnable2(GL_BLEND);
	drawCenteredString(minecraft->font, "Direct Connection", width / 2, height < 220 ? 10 : 20, WHITE);
	drawString(minecraft->font, "Server Address", tbAddress->x, tbAddress->y - 11, GRAY);
	tbAddress->render(minecraft, xm, ym);
	if (!error.empty())
		drawCenteredString(minecraft->font, error, width / 2, tbAddress->y + tbAddress->h + 5, 0xffff5555);
	bJoin->active = !Util::stringTrim(tbAddress->text).empty();
	Screen::render(xm, ym, a);
	glDisable2(GL_BLEND);
}

void JavaDirectConnectScreen::join()
{
	std::string address = Util::stringTrim(tbAddress->text);
	if (address.empty()) return;
	lastDirectAddress = address;
	tbAddress->loseFocus(minecraft);
	if (!joinAddress(minecraft, address)) {
		error = "Unknown host";
		tbAddress->setFocus(minecraft);
	}
}

void JavaDirectConnectScreen::back()
{
	tbAddress->loseFocus(minecraft);
	backToMultiplayer(minecraft);
}

void JavaDirectConnectScreen::buttonClicked(Button* button)
{
	if (button == bJoin) join();
	else if (button == bCancel) back();
}

void JavaDirectConnectScreen::keyPressed(int key)
{
	if (key == Keyboard::KEY_ESCAPE) { back(); return; }
	if (key == Keyboard::KEY_RETURN) { join(); return; }
	if (tbAddress->focused && tbAddress->handleEditKey(key)) { error.clear(); return; }
}

void JavaDirectConnectScreen::keyboardNewChar(char c)
{
	if (c < 32 || c >= 127) return;
	if (!tbAddress->focused) tbAddress->setFocus(minecraft);
	tbAddress->insertChar(c, 128);
	error.clear();
}

bool JavaDirectConnectScreen::handleBackEvent(bool isDown)
{
	if (!isDown) back();
	return true;
}

//
// Delete Server
//
JavaDeleteServerScreen::JavaDeleteServerScreen(int index, const std::string& name)
:	ConfirmScreen(NULL, "Are you sure you want to remove this server?",
		"'" + name + "' will be lost forever! (A long time!)", "Delete", "Cancel", 0),
	index(index)
{
}

void JavaDeleteServerScreen::postResult(bool isOk)
{
	if (isOk) {
		std::vector<SavedServer> servers = SavedServer::load(minecraft);
		if (index >= 0 && index < (int)servers.size()) {
			servers.erase(servers.begin() + index);
			SavedServer::save(minecraft, servers);
		}
	}
	backToMultiplayer(minecraft);
}
