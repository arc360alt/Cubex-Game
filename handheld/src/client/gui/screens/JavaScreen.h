#ifndef NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaScreen_H__
#define NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaScreen_H__

// Shared bits for the PC menus laid out like Java Edition's (title screen,
// multiplayer, options): the darker list area with its separator lines,
// text that's cut short with "..." when it doesn't fit, and clipping a
// scrolling list to its area.

#include "../Screen.h"
#include "../Gui.h"
#include "../Font.h"
#include "../../Minecraft.h"
#include "../../renderer/gles.h"
#include <string>
#include <cstdio>

class JavaScreen : public Screen
{
public:
	static const int WHITE = (int)0xffffffff;
	static const int GRAY = (int)0xffa0a0a0;
	static const int DARK_GRAY = (int)0xff808080;

	static std::string fitText(Font* font, const std::string& s, int maxWidth) {
		if (maxWidth <= 0) return "";
		if (font->width(s) <= maxWidth) return s;
		std::string out = s;
		while (!out.empty() && font->width(out + "...") > maxWidth)
			out.erase(out.size() - 1);
		return out + "...";
	}

protected:
	// The list area between top and bottom: darker, with a line above and below.
	void renderListArea(int top, int bottom) {
		fill(0, top, width, bottom, 0x60000000);
		fill(0, top - 1, width, top, 0xff000000);
		fill(0, top, width, top + 1, 0x40ffffff);
		fill(0, bottom - 1, width, bottom, 0xff000000);
		fill(0, bottom, width, bottom + 1, 0x40ffffff);
	}

	// Only draw between top and bottom until endClip().
	void beginClip(int top, int bottom) {
		const float scale = Gui::GuiScale;
		glEnable2(GL_SCISSOR_TEST);
		glScissor(0, (GLint)(minecraft->height - scale * bottom), (GLsizei)(scale * width), (GLsizei)(scale * (bottom - top)));
	}
	void endClip() { glDisable2(GL_SCISSOR_TEST); }

	// A scrollbar on the right of a list, Java style.
	void renderScrollbar(int x, int top, int bottom, int contentH, float scroll) {
		const int viewH = bottom - top;
		const int maxScroll = contentH - viewH;
		if (maxScroll <= 0) return;
		int thumbH = viewH * viewH / contentH;
		if (thumbH < 32) thumbH = 32;
		if (thumbH > viewH - 8) thumbH = viewH - 8;
		const int thumbY = top + (int)((viewH - thumbH) * scroll / maxScroll);
		fill(x, top, x + 6, bottom, 0xff000000);
		fill(x, thumbY, x + 6, thumbY + thumbH, 0xff808080);
		fill(x, thumbY, x + 5, thumbY + thumbH - 1, 0xffc0c0c0);
	}

	// "3/16" in grey, right-aligned to x (Java: left of the ping bars)
	void renderPlayerCount(Font* font, int x, int y, int players, int maxPlayers) {
		if (players < 0 || maxPlayers <= 0) return;
		char buf[24];
		sprintf(buf, "%d/%d", players, maxPlayers);
		font->draw(buf, (float)(x - font->width(buf)), (float)y, DARK_GRAY);
	}

	// A 2-bar..5-bar signal icon for a ping (ms), or a red cross when offline
	// (latencyMs < 0); drawn 10x8 at (x, y).
	void renderPingBars(int x, int y, int latencyMs) {
		if (latencyMs < 0) {
			for (int i = 0; i < 7; ++i) {
				fill(x + 1 + i, y + i, x + 3 + i, y + i + 1, 0xffd03030);
				fill(x + 7 - i, y + i, x + 9 - i, y + i + 1, 0xffd03030);
			}
			return;
		}
		int bars = latencyMs < 150 ? 5 : latencyMs < 300 ? 4 : latencyMs < 600 ? 3 : latencyMs < 1000 ? 2 : 1;
		for (int i = 0; i < 5; ++i) {
			int h = 2 + i * 2;
			int col = i < bars ? 0xff30d030 : 0xff404040;
			fill(x + i * 2, y + 8 - h, x + i * 2 + 1, y + 8, col);
		}
	}
};

#endif /*NET_MINECRAFT_CLIENT_GUI_SCREENS__JavaScreen_H__*/
