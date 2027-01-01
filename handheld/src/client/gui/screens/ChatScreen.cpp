#include "ChatScreen.h"
#include "../Gui.h"
#include "../../Minecraft.h"
#include "../../player/LocalPlayer.h"
#include "../components/TextBox.h"
#include "../../../network/RakNetInstance.h"
#include "../../../network/ServerSideNetworkHandler.h"
#include "../../../network/packet/ChatPacket.h"
#include "../../../platform/input/Keyboard.h"
#include "../../../platform/input/Mouse.h"
#include "../../../world/level/Level.h"
#include "../../../world/level/Region.h"
#include "../../renderer/LevelRenderer.h"
#include "../../../world/entity/player/Player.h"
#include "../../../SharedConstants.h"
#include "../../../util/StringUtils.h"

std::vector<std::string> ChatScreen::sent;

ChatScreen::ChatScreen()
	: textBox(NULL), caretTick(0), historyPos(-1), matchIndex(-1) {
}

ChatScreen::~ChatScreen() {
	delete textBox;
	minecraft->gui.chatScroll = 0;
}

void ChatScreen::init() {
	super::init();
	textBox = new TextBox(0, "");
	textBox->w = width - 8;
	textBox->h = 18;
	textBoxes.push_back(textBox);
	textBox->setFocus(minecraft);
}

void ChatScreen::setupPositions() {
	if (!textBox)
		return;

	textBox->x = 4;
	textBox->y = height - 22;
	textBox->w = width - 8;
}

void ChatScreen::tick() {
	++caretTick;
	// the wheel scrolls back through the chat
	const float dy = Mouse::consumeScrollY();
	if (dy != 0) {
		int s = minecraft->gui.chatScroll + (dy > 0 ? 3 : -3);
		const int most = (int)minecraft->gui.guiMessages.size() * 3;
		minecraft->gui.chatScroll = s < 0 ? 0 : (s > most ? most : s);
	}
}

// Tab: finish the command (at the start) or player name (anywhere else)
// being typed; again: the next one that fits
void ChatScreen::complete() {
	if (!textBox) return;
	if (matchIndex >= 0 && !matches.empty()) {
		matchIndex = (matchIndex + 1) % (int)matches.size();
	} else {
		const std::string text = textBox->text;
		const size_t space = text.rfind(' ');
		const std::string word = space == std::string::npos ? text : text.substr(space + 1);
		completeBase = space == std::string::npos ? std::string() : text.substr(0, space + 1);
		matches.clear();
		std::vector<std::string> options;
		if (completeBase.empty() && !word.empty() && word[0] == '/') {
			static const char* COMMANDS[] = { "/help", "/list", "/op", "/deop", "/say", "/time", "/tp",
				"/setspawn", "/gamemode", "/find", "/give", "/weather", "/fullbright" };
			for (unsigned i = 0; i < sizeof(COMMANDS) / sizeof(COMMANDS[0]); ++i) options.push_back(COMMANDS[i]);
		} else if (minecraft->level) {
			for (unsigned i = 0; i < minecraft->level->players.size(); ++i)
				options.push_back(minecraft->level->players[i]->name);
		}
		std::string lw = word;
		for (size_t i = 0; i < lw.size(); ++i) if (lw[i] >= 'A' && lw[i] <= 'Z') lw[i] += 32;
		for (size_t i = 0; i < options.size(); ++i) {
			std::string lo = options[i];
			for (size_t j = 0; j < lo.size(); ++j) if (lo[j] >= 'A' && lo[j] <= 'Z') lo[j] += 32;
			if (lo.compare(0, lw.size(), lw) == 0) matches.push_back(options[i]);
		}
		if (matches.empty()) return;
		matchIndex = 0;
	}
	textBox->text = completeBase + matches[matchIndex];
	textBox->cursorPos = -1;
}

bool ChatScreen::handleBackEvent(bool isDown) {
	if (!isDown)
		minecraft->setScreen(NULL);
	return true;
}

void ChatScreen::sendMessage(bool close) {
	if (!textBox)
		return;

	std::string message = Util::stringTrim(textBox->text);
	if (!message.empty()) {
		// (Up gets it back)
		if (sent.empty() || sent.back() != message) sent.push_back(message);
		if (sent.size() > 100) sent.erase(sent.begin());
		historyPos = -1;
		if ((int)message.size() > SharedConstants::MaxChatLength)
			message = message.substr(0, SharedConstants::MaxChatLength);

		bool handledLocally = false;
		// /fullbright [on|off]: a client-side view setting, never sent
		{
			std::string lower = message;
			for (size_t i = 0; i < lower.size(); ++i) if (lower[i] >= 'A' && lower[i] <= 'Z') lower[i] += 32;
			if (lower == "/fullbright" || lower == "/fullbright on" || lower == "/fullbright off") {
				const bool on = lower == "/fullbright on" ? true : lower == "/fullbright off" ? false : !Level::fullbright;
				Level::fullbright = on;
				Region::fullbright = on;
				if (minecraft->levelRenderer) minecraft->levelRenderer->allChanged();   // re-mesh with it
				minecraft->gui.addMessage(on ? "Fullbright on" : "Fullbright off");
				handledLocally = true;
			}
		}
		if (!handledLocally && minecraft->isOnline() && minecraft->raknetInstance->isServer() && !minecraft->isOnlineClient()) {
			ServerSideNetworkHandler* serverHandler = dynamic_cast<ServerSideNetworkHandler*>(minecraft->netCallback);
			if (serverHandler && minecraft->player) {
				ChatPacket packet(message, false);
				serverHandler->handle(minecraft->player->owner, &packet);
				handledLocally = true;
			}
		}

		if (!handledLocally) {
			if (minecraft->isOnline()) {
				ChatPacket packet(message, false);
				minecraft->raknetInstance->send(packet);
			} else if (minecraft->player) {
				minecraft->gui.addMessage("<" + minecraft->player->name + "> " + message);
			}
		}
	}

	if (close) minecraft->setScreen(NULL);
	else if (textBox) { textBox->text = ""; textBox->cursorPos = -1; }
}

void ChatScreen::keyPressed(int eventKey) {
	if (eventKey == Keyboard::KEY_ESCAPE) {
		minecraft->setScreen(NULL);
		return;
	}

	if (eventKey == Keyboard::KEY_RETURN) {
		sendMessage();
		return;
	}

	if (eventKey == Keyboard::KEY_TAB) {
		complete();
		return;
	}
	matchIndex = -1;   // (anything else: Tab starts afresh)

	// Up/Down: back and forward through what you've sent
	if ((eventKey == Keyboard::KEY_UP || eventKey == Keyboard::KEY_DOWN) && textBox) {
		if (sent.empty()) return;
		if (historyPos < 0) typed = textBox->text;
		if (eventKey == Keyboard::KEY_UP)
			historyPos = historyPos < 0 ? (int)sent.size() - 1 : (historyPos > 0 ? historyPos - 1 : 0);
		else if (historyPos >= 0)
			historyPos = historyPos + 1 < (int)sent.size() ? historyPos + 1 : -1;
		textBox->text = historyPos < 0 ? typed : sent[historyPos];
		textBox->cursorPos = -1;
		return;
	}
	// (Page Up/Down: the chat, as the wheel)
	if (eventKey == Keyboard::KEY_PAGEUP) { minecraft->gui.chatScroll += 9; return; }
	if (eventKey == Keyboard::KEY_PAGEDOWN) { minecraft->gui.chatScroll = minecraft->gui.chatScroll > 9 ? minecraft->gui.chatScroll - 9 : 0; return; }

	if (textBox && textBox->handleEditKey(eventKey))
		return;
}

void ChatScreen::keyboardNewChar(char inputChar) {
	if (!textBox)
		return;
	matchIndex = -1;

	if (inputChar >= 32 && inputChar < 127)
		textBox->insertChar(inputChar, SharedConstants::MaxChatLength);
}

void ChatScreen::mouseClicked(int x, int y, int buttonNum) {
	super::mouseClicked(x, y, buttonNum);
	if (!textBox)
		return;

	const bool inside = x >= textBox->x && x < textBox->x + textBox->w && y >= textBox->y && y < textBox->y + textBox->h;
	if (inside)
		textBox->setFocus(minecraft);
}
void ChatScreen::render(int xm, int ym, float a)
{
	fill(2, height - 58, width - 2, height - 2, 0x90000000);
	font->drawShadow("Chat", 4, (float)(height - 56), 0xffffffff);
	font->drawShadow("Enter to send, Esc to cancel", 4, (float)(height - 46), 0xffc0c0c0);
	minecraft->gui.renderChatMessages(height - 24, 20, true, font);
	if (textBox)
		textBox->render(minecraft, xm, ym);
}
