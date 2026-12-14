// ISurface implementation on top of the engine's 2D drawing.
// Based on kungfulon's BaseUISurface (GPLv3).
#include <algorithm>
#include <map>
#include <unordered_map>
#include <set>
#include <string>
#include <string.h>
#include <math.h>
#include <vector>

#include "surface.h"
#include "fonts.h"
#include "Cursor.h"

namespace
{
const vgui2_engine_t *g_Engine;

constexpr int ATLAS_SIZE = 512;
constexpr int ATLAS_SLOT_BASE = 100000;

struct Texture
{
	int texnum = 0;
	int wide = 0;
	int tall = 0;
	std::string file; // last file requested, so a missing one isn't searched every frame
	std::vector<unsigned char> pixels; // RGBA, only for textures uploaded from memory
};

struct Glyph
{
	int page = -1;
	float s0 = 0, t0 = 0, s1 = 0, t1 = 0;
	int a = 0, b = 0, c = 0, tall = 0;
};

struct Page
{
	int texnum = 0;
	int x = 1, y = 1, row = 0;
	bool dirty = false; // has glyphs that aren't uploaded yet
	std::vector<unsigned char> pixels = std::vector<unsigned char>(ATLAS_SIZE * ATLAS_SIZE * 4, 0);
};

struct PaintState
{
	int tx, ty;
	int clip[4];
};

std::vector<Texture> g_Textures(1); // id 0 is invalid
// looked up for every character on every frame
std::unordered_map<unsigned long long, Glyph> g_Glyphs;
std::vector<Page> g_Pages;
std::set<int> g_PreparedFonts;
std::vector<PaintState> g_PaintStack;
PaintState g_Paint = { 0, 0, { 0, 0, 100000, 100000 } };
int g_Screen[2] = { 640, 480 };

Texture *GetTexture(int id)
{
	if (id <= 0 || id >= (int)g_Textures.size())
		return nullptr;
	return &g_Textures[id];
}

// Clips a quad to the current clip rect and sends it to the engine
void Quad(int texnum, float x0, float y0, float x1, float y1, float s0, float t0, float s1, float t1,
    const unsigned char *color, bool additive)
{
	if (color[3] == 0 || x1 <= x0 || y1 <= y0)
		return;

	float cx0 = std::max(x0, (float)g_Paint.clip[0]);
	float cy0 = std::max(y0, (float)g_Paint.clip[1]);
	float cx1 = std::min(x1, (float)g_Paint.clip[2]);
	float cy1 = std::min(y1, (float)g_Paint.clip[3]);

	if (cx1 <= cx0 || cy1 <= cy0)
		return;

	float ds = (s1 - s0) / (x1 - x0);
	float dt = (t1 - t0) / (y1 - y0);

	g_Engine->DrawQuad(texnum, cx0, cy0, cx1, cy1,
	    s0 + (cx0 - x0) * ds, t0 + (cy0 - y0) * dt, s1 - (x1 - cx1) * ds, t1 - (y1 - cy1) * dt,
	    color, additive);
}

// Adds a glyph to the atlas, FlushPages uploads it
const Glyph *AddGlyph(int font, int ch)
{
	unsigned long long key = ((unsigned long long)(unsigned int)font << 32) | (unsigned int)ch;
	auto it = g_Glyphs.find(key);
	if (it != g_Glyphs.end())
		return &it->second;

	Glyph glyph;
	Font_CharABC(font, ch, glyph.a, glyph.b, glyph.c);
	glyph.tall = Font_Tall(font);

	GlyphBitmap bitmap;
	if (ch > ' ' && Font_Rasterize(font, ch, bitmap))
	{
		if (g_Pages.empty())
			g_Pages.emplace_back();

		Page *page = &g_Pages.back();

		if (page->x + bitmap.wide + 1 > ATLAS_SIZE)
		{
			page->x = 1;
			page->y += page->row + 1;
			page->row = 0;
		}

		if (page->y + bitmap.tall + 1 > ATLAS_SIZE)
		{
			g_Pages.emplace_back();
			page = &g_Pages.back();
		}

		for (int row = 0; row < bitmap.tall; row++)
		{
			memcpy(&page->pixels[((page->y + row) * ATLAS_SIZE + page->x) * 4],
			    &bitmap.rgba[row * bitmap.wide * 4], bitmap.wide * 4);
		}

		glyph.page = (int)g_Pages.size() - 1;
		glyph.s0 = page->x / (float)ATLAS_SIZE;
		glyph.t0 = page->y / (float)ATLAS_SIZE;
		glyph.s1 = (page->x + bitmap.wide) / (float)ATLAS_SIZE;
		glyph.t1 = (page->y + bitmap.tall) / (float)ATLAS_SIZE;

		page->x += bitmap.wide + 1;
		page->row = std::max(page->row, bitmap.tall);
		page->dirty = true;
	}

	return &(g_Glyphs[key] = glyph);
}

void FlushPages()
{
	for (size_t i = 0; i < g_Pages.size(); i++)
	{
		Page &page = g_Pages[i];
		if (!page.dirty)
			continue;

		page.texnum = g_Engine->UploadTexture(ATLAS_SLOT_BASE + (int)i, page.texnum,
		    page.pixels.data(), ATLAS_SIZE, ATLAS_SIZE);
		page.dirty = false;
	}
}

const Glyph *GetGlyph(int font, int ch)
{
	// An upload replaces the whole page, so do the common characters of a font
	// at once instead of one upload for every new letter on screen
	if (g_PreparedFonts.insert(font).second)
	{
		for (int i = ' '; i < 127; i++)
			AddGlyph(font, i);
	}

	const Glyph *glyph = AddGlyph(font, ch);
	FlushPages();
	return glyph;
}

class CSurface : public vgui2::ISurface
{
public:
	CSurface()
	{
		strcpy(m_Language, "english");
	}

	void Shutdown() override {}
	void RunFrame() override {}

	vgui2::VPANEL GetEmbeddedPanel() override { return m_Embedded; }
	void SetEmbeddedPanel(vgui2::VPANEL panel) override { m_Embedded = panel; }

	void PushMakeCurrent(vgui2::VPANEL panel, bool useInsets) override
	{
		int inset[4] = { 0, 0, 0, 0 };
		int x, y;

		if (useInsets)
			vgui2::ipanel()->GetInset(panel, inset[0], inset[1], inset[2], inset[3]);

		vgui2::ipanel()->GetAbsPos(panel, x, y);

		g_PaintStack.push_back(g_Paint);
		g_Paint.tx = x + inset[0];
		g_Paint.ty = y + inset[1];
		vgui2::ipanel()->GetClipRect(panel, g_Paint.clip[0], g_Paint.clip[1], g_Paint.clip[2], g_Paint.clip[3]);
	}

	void PopMakeCurrent(vgui2::VPANEL panel) override
	{
		if (!g_PaintStack.empty())
		{
			g_Paint = g_PaintStack.back();
			g_PaintStack.pop_back();
		}
	}

	void DrawSetColor(int r, int g, int b, int a) override { SetColor(m_Color, r, g, b, a); }
	void DrawSetColor(Color col) override { SetColor(m_Color, col.r(), col.g(), col[2], col.a()); }

	void DrawFilledRect(int x0, int y0, int x1, int y1) override
	{
		Quad(0, x0 + g_Paint.tx, y0 + g_Paint.ty, x1 + g_Paint.tx, y1 + g_Paint.ty, 0, 0, 1, 1, m_Color, false);
	}

	void DrawOutlinedRect(int x0, int y0, int x1, int y1) override
	{
		DrawFilledRect(x0, y0, x1, y0 + 1);
		DrawFilledRect(x0, y1 - 1, x1, y1);
		DrawFilledRect(x0, y0 + 1, x0 + 1, y1 - 1);
		DrawFilledRect(x1 - 1, y0 + 1, x1, y1 - 1);
	}

	void DrawLine(int x0, int y0, int x1, int y1) override
	{
		if (x0 == x1 || y0 == y1)
		{
			DrawFilledRect(std::min(x0, x1), std::min(y0, y1), std::max(x0, x1) + 1, std::max(y0, y1) + 1);
			return;
		}

		float dx = (float)(x1 - x0), dy = (float)(y1 - y0);
		float len = sqrtf(dx * dx + dy * dy);
		float nx = -dy / len * 0.5f, ny = dx / len * 0.5f;
		float ax = (float)(x0 + g_Paint.tx), ay = (float)(y0 + g_Paint.ty);
		float bx = (float)(x1 + g_Paint.tx), by = (float)(y1 + g_Paint.ty);
		float verts[16] = {
			ax + nx, ay + ny, 0, 0,
			bx + nx, by + ny, 1, 0,
			bx - nx, by - ny, 1, 1,
			ax - nx, ay - ny, 0, 1
		};
		g_Engine->DrawPolygon(0, 4, verts, m_Color);
	}

	void DrawPolyLine(int *px, int *py, int numPoints) override
	{
		for (int i = 0; i < numPoints; i++)
			DrawLine(px[i], py[i], px[(i + 1) % numPoints], py[(i + 1) % numPoints]);
	}

	void DrawSetTextFont(vgui2::HFont font) override { m_Font = (int)font; }
	void DrawSetTextColor(int r, int g, int b, int a) override { SetColor(m_TextColor, r, g, b, a); }
	void DrawSetTextColor(Color col) override { SetColor(m_TextColor, col.r(), col.g(), col[2], col.a()); }

	void DrawSetTextPos(int x, int y) override
	{
		m_TextX = x;
		m_TextY = y;
	}

	void DrawGetTextPos(int &x, int &y) override
	{
		x = m_TextX;
		y = m_TextY;
	}

	void DrawPrintText(const wchar_t *text, int textLen) override
	{
		for (int i = 0; text && i < textLen && text[i]; i++)
			Char(text[i], false);
	}

	void DrawUnicodeChar(wchar_t wch) override { Char(wch, false); }
	void DrawUnicodeCharAdd(wchar_t wch) override { Char(wch, true); }
	void DrawFlushText() override {}

	vgui2::IHTML *CreateHTMLWindow(vgui2::IHTMLEvents *, vgui2::VPANEL) override { return nullptr; }
	void PaintHTMLWindow(vgui2::IHTML *) override {}
	void DeleteHTMLWindow(vgui2::IHTML *) override {}

	void DrawSetTextureFile(int id, const char *filename, int, bool forceReload) override
	{
		Texture *tex = GetTexture(id);
		if (!tex || !filename)
			return;

		if (forceReload || tex->file != filename)
		{
			tex->file = filename;
			tex->texnum = g_Engine->LoadTextureFile(filename);
			if (tex->texnum)
				g_Engine->GetTextureSize(tex->texnum, &tex->wide, &tex->tall);
		}

		m_Texture = id;
	}

	void DrawSetTextureRGBA(int id, const unsigned char *rgba, int wide, int tall, int, bool) override
	{
		Texture *tex = GetTexture(id);
		if (!tex || !rgba || wide <= 0 || tall <= 0)
			return;

		tex->pixels.assign(rgba, rgba + wide * tall * 4);
		tex->wide = wide;
		tex->tall = tall;
		tex->texnum = g_Engine->UploadTexture(id, tex->texnum, tex->pixels.data(), wide, tall);
		m_Texture = id;
	}

	void DrawSetTexture(int id) override { m_Texture = id; }

	void DrawGetTextureSize(int id, int &wide, int &tall) override
	{
		Texture *tex = GetTexture(id);
		wide = tex ? tex->wide : 0;
		tall = tex ? tex->tall : 0;
	}

	void DrawTexturedRect(int x0, int y0, int x1, int y1) override { TexturedRect(x0, y0, x1, y1, false); }
	bool IsTextureIDValid(int id) override { return GetTexture(id) != nullptr; }

	int CreateNewTextureID(bool) override
	{
		g_Textures.emplace_back();
		return (int)g_Textures.size() - 1;
	}

	void GetScreenSize(int &wide, int &tall) override
	{
		wide = g_Screen[0];
		tall = g_Screen[1];
	}

	void SetAsTopMost(vgui2::VPANEL, bool) override {}

	void BringToFront(vgui2::VPANEL panel) override
	{
		vgui2::ipanel()->MoveToFront(panel);
		if (vgui2::ipanel()->IsPopup(panel))
			MovePopupToFront(panel);
	}

	void SetForegroundWindow(vgui2::VPANEL panel) override { BringToFront(panel); }
	void SetPanelVisible(vgui2::VPANEL, bool) override {}

	void SetMinimized(vgui2::VPANEL panel, bool state) override
	{
		if (state)
		{
			vgui2::ipanel()->SetPlat(panel, MinimizedPlat());
			vgui2::ipanel()->SetVisible(panel, false);
		}
		else
		{
			vgui2::ipanel()->SetPlat(panel, nullptr);
		}
	}

	bool IsMinimized(vgui2::VPANEL panel) override { return vgui2::ipanel()->Plat(panel) == MinimizedPlat(); }
	void FlashWindow(vgui2::VPANEL, bool) override {}
	void SetTitle(vgui2::VPANEL, const wchar_t *) override {}
	void SetAsToolBar(vgui2::VPANEL, bool) override {}

	void CreatePopup(vgui2::VPANEL panel, bool, bool, bool, bool mouseInput, bool kbInput) override
	{
		if (!vgui2::ipanel()->GetParent(panel))
			vgui2::ipanel()->SetParent(panel, m_Embedded);

		vgui2::ipanel()->SetPopup(panel, true);
		vgui2::ipanel()->SetKeyBoardInputEnabled(panel, kbInput);
		vgui2::ipanel()->SetMouseInputEnabled(panel, mouseInput);

		if (std::find(m_Popups.begin(), m_Popups.end(), panel) == m_Popups.end())
			m_Popups.push_back(panel);
	}

	void SwapBuffers(vgui2::VPANEL) override {}
	void Invalidate(vgui2::VPANEL) override {}
	void SetCursor(vgui2::HCursor cursor) override { m_Cursor = cursor; }
	// client.dll captures the mouse whenever this is false. The cursor is dc_none
	// while it hovers no panel, so an open dialog has to count as well.
	bool IsCursorVisible() override { return m_NeedMouse || m_Cursor != vgui2::dc_none; }
	void ApplyChanges() override {}
	bool IsWithin(int, int) override { return true; }
	bool HasFocus() override { return true; }
	bool SupportsFeature(SurfaceFeature_e feature) override { return feature == ANTIALIASED_FONTS; }

	void RestrictPaintToSinglePanel(vgui2::VPANEL panel) override
	{
		m_Restricted = panel;
		vgui2::input()->SetAppModalSurface(panel);
	}

	void SetModalPanel(vgui2::VPANEL) override {}
	vgui2::VPANEL GetModalPanel() override { return m_Restricted; }
	void UnlockCursor() override {}
	void LockCursor() override {}
	void SetTranslateExtendedKeys(bool) override {}

	vgui2::VPANEL GetTopmostPopup() override { return m_Popups.empty() ? 0 : m_Popups.back(); }

	void SetTopLevelFocus(vgui2::VPANEL panel) override
	{
		while (panel)
		{
			if (vgui2::ipanel()->IsPopup(panel) && vgui2::ipanel()->IsMouseInputEnabled(panel))
			{
				BringToFront(panel);
				break;
			}
			panel = vgui2::ipanel()->GetParent(panel);
		}
	}

	vgui2::HFont CreateFont() override { return Font_Create(); }

	bool AddGlyphSetToFont(vgui2::HFont font, const char *fontName, int tall, int weight, int blur, int scanlines, int flags, int lowRange, int highRange) override
	{
		constexpr int FLAG_ANTIALIAS = 0x010; // not in vgui2-dev's enum
		constexpr int FLAG_ADDITIVE = 0x100;
		return Font_AddGlyphSet((int)font, fontName, tall, weight,
		    flags & FONTFLAG_ITALIC, flags & FONTFLAG_UNDERLINE, flags & FONTFLAG_STRIKEOUT, flags & FONTFLAG_SYMBOL,
		    flags & FLAG_ANTIALIAS, lowRange, highRange,
		    blur, scanlines, (flags & FLAG_ADDITIVE) != 0);
	}

	bool AddCustomFontFile(const char *fontFileName) override
	{
		char path[1024];
		if (!fontFileName || !vgui2::filesystem()->GetLocalPath(fontFileName, path, sizeof(path)))
			return false;
		return Font_AddCustomFile(path);
	}

	int GetFontTall(vgui2::HFont font) override { return Font_Tall((int)font); }
	void GetCharABCwide(vgui2::HFont font, int ch, int &a, int &b, int &c) override { Font_CharABC((int)font, ch, a, b, c); }

	int GetCharacterWidth(vgui2::HFont font, int ch) override
	{
		int a, b, c;
		Font_CharABC((int)font, ch, a, b, c);
		return a + b + c;
	}

	void GetTextSize(vgui2::HFont font, const wchar_t *text, int &wide, int &tall) override
	{
		tall = Font_Tall((int)font);
		wide = 0;
		int line = 0;

		for (; text && *text; text++)
		{
			if (*text == L'\n')
			{
				tall += Font_Tall((int)font);
				line = 0;
				continue;
			}
			line += GetCharacterWidth(font, *text);
			wide = std::max(wide, line);
		}
	}

	vgui2::VPANEL GetNotifyPanel() override { return 0; }
	void SetNotifyIcon(vgui2::VPANEL, vgui2::HTexture, vgui2::VPANEL, const char *) override {}

	void PlaySound(const char *fileName) override
	{
		if (fileName)
			g_Engine->PlaySound(fileName);
	}

	int GetPopupCount() override { return (int)m_Popups.size(); }
	vgui2::VPANEL GetPopup(int index) override { return index >= 0 && index < (int)m_Popups.size() ? m_Popups[index] : 0; }

	bool ShouldPaintChildPanel(vgui2::VPANEL panel) override
	{
		if (m_Restricted && vgui2::ipanel()->HasParent(panel, m_Restricted))
			return false;

		if (!vgui2::ipanel()->IsPopup(panel))
			return true;

		if (std::find(m_Popups.begin(), m_Popups.end(), panel) != m_Popups.end())
			vgui2::ipanel()->Render_SetPopupVisible(panel, true);

		return false;
	}

	bool RecreateContext(vgui2::VPANEL) override { return true; }

	void AddPanel(vgui2::VPANEL panel) override
	{
		if (vgui2::ipanel()->IsPopup(panel))
			CreatePopup(panel, false, false, false, true, true);
	}

	void ReleasePanel(vgui2::VPANEL panel) override
	{
		m_Popups.erase(std::remove(m_Popups.begin(), m_Popups.end(), panel), m_Popups.end());
		if (m_Restricted == panel)
			m_Restricted = 0;
	}

	void MovePopupToFront(vgui2::VPANEL panel) override
	{
		auto it = std::find(m_Popups.begin(), m_Popups.end(), panel);
		if (it != m_Popups.end())
		{
			m_Popups.erase(it);
			m_Popups.push_back(panel);
		}
	}

	void MovePopupToBack(vgui2::VPANEL panel) override
	{
		auto it = std::find(m_Popups.begin(), m_Popups.end(), panel);
		if (it != m_Popups.end())
		{
			m_Popups.erase(it);
			m_Popups.insert(m_Popups.begin(), panel);
		}
	}

	void SolveTraverse(vgui2::VPANEL panel, bool forceApplySchemeSettings) override
	{
		SchemeTraverse(panel, forceApplySchemeSettings);
		ThinkTraverse(panel);
		LayoutTraverse(panel);
	}

	void PaintTraverse(vgui2::VPANEL panel) override
	{
		if (!vgui2::ipanel()->IsVisible(panel))
			return;

		if (panel != m_Embedded)
		{
			vgui2::ipanel()->PaintTraverse(panel, true, true);
			return;
		}

		if (m_Restricted)
			panel = m_Restricted;

		// painting can create or destroy popups, so work on a copy
		std::vector<vgui2::VPANEL> popups = m_Popups;

		for (auto popup : popups)
			vgui2::ipanel()->Render_SetPopupVisible(popup, false);

		vgui2::ipanel()->PaintTraverse(panel, true, true);

		popups = m_Popups;
		for (auto popup : popups)
		{
			if (vgui2::ipanel()->Render_GetPopupVisible(popup))
				vgui2::ipanel()->PaintTraverse(popup, true, true);
		}
	}

	void EnableMouseCapture(vgui2::VPANEL, bool) override {}

	void GetWorkspaceBounds(int &x, int &y, int &wide, int &tall) override
	{
		x = 0;
		y = 0;
		GetScreenSize(wide, tall);
	}

	void GetAbsoluteWindowBounds(int &x, int &y, int &wide, int &tall) override { GetWorkspaceBounds(x, y, wide, tall); }

	void GetProportionalBase(int &width, int &height) override
	{
		width = 640;
		height = 480;
	}

	void CalculateMouseVisible() override
	{
		if (m_IgnoreMouseVisCalc)
			return;

		m_NeedMouse = false;
		m_NeedKB = false;

		for (auto popup : m_Popups)
		{
			vgui2::VPANEL panel = popup;
			bool visible = true;

			while (panel && visible)
			{
				visible = vgui2::ipanel()->IsVisible(panel);
				panel = vgui2::ipanel()->GetParent(panel);
			}

			if (!visible)
				continue;

			m_NeedMouse = m_NeedMouse || vgui2::ipanel()->IsMouseInputEnabled(popup);
			m_NeedKB = m_NeedKB || vgui2::ipanel()->IsKeyBoardInputEnabled(popup);
		}

		if (!m_NeedMouse)
			m_Cursor = vgui2::dc_none;
		else if (m_Cursor == vgui2::dc_none)
			m_Cursor = vgui2::dc_arrow;
	}

	bool NeedKBInput() override { return m_NeedKB; }
	bool HasCursorPosFunctions() override { return true; }
	void SurfaceGetCursorPos(int &x, int &y) override { g_Engine->GetCursorPos(&x, &y); }
	void SurfaceSetCursorPos(int x, int y) override { g_Engine->SetCursorPos(x, y); }

	void DrawTexturedPolygon(vgui2::VGuiVertex *vertices, int n) override
	{
		Texture *tex = GetTexture(m_Texture);
		if (!tex || n < 3 || n > 256)
			return;

		float verts[256 * 4];
		for (int i = 0; i < n; i++)
		{
			verts[i * 4 + 0] = (float)(vertices[i].GetX() + g_Paint.tx);
			verts[i * 4 + 1] = (float)(vertices[i].GetY() + g_Paint.ty);
			verts[i * 4 + 2] = vertices[i].GetU();
			verts[i * 4 + 3] = vertices[i].GetV();
		}
		g_Engine->DrawPolygon(tex->texnum, n, verts, m_Color);
	}

	int GetFontAscent(vgui2::HFont font, wchar_t) override { return Font_Ascent((int)font); }
	void SetAllowHTMLJavaScript(bool) override {}

	void SetLanguage(const char *lang) override
	{
		strncpy(m_Language, lang ? lang : "english", sizeof(m_Language) - 1);
		m_Language[sizeof(m_Language) - 1] = '\0';
	}

	const char *GetLanguage() override { return m_Language; }

	bool DeleteTextureByID(int id) override
	{
		Texture *tex = GetTexture(id);
		if (!tex)
			return false;

		// textures loaded from files may be shared, only free our own
		if (tex->texnum && !tex->pixels.empty())
			g_Engine->FreeTexture(tex->texnum);

		*tex = Texture();
		return true;
	}

	void DrawUpdateRegionTextureBGRA(int id, int x, int y, const unsigned char *data, int wide, int tall) override
	{
		Texture *tex = GetTexture(id);
		if (!tex || tex->pixels.empty() || !data)
			return;

		for (int row = 0; row < tall && y + row < tex->tall; row++)
		{
			for (int col = 0; col < wide && x + col < tex->wide; col++)
				CopyBGRA(&tex->pixels[((y + row) * tex->wide + x + col) * 4], &data[(row * wide + col) * 4]);
		}

		tex->texnum = g_Engine->UploadTexture(id, tex->texnum, tex->pixels.data(), tex->wide, tex->tall);
	}

	void DrawSetTextureBGRA(int id, const unsigned char *bgra, int wide, int tall) override
	{
		if (!bgra || wide <= 0 || tall <= 0)
			return;

		std::vector<unsigned char> rgba(wide * tall * 4);
		for (int i = 0; i < wide * tall; i++)
			CopyBGRA(&rgba[i * 4], &bgra[i * 4]);

		DrawSetTextureRGBA(id, rgba.data(), wide, tall, 0, false);
	}

	void CreateBrowser(vgui2::VPANEL, IHTMLResponses *, bool, const char *) override {}
	void RemoveBrowser(vgui2::VPANEL, IHTMLResponses *) override {}
	IHTMLChromeController *AccessChromeHTMLController() override { return nullptr; }

	// Added by the 25th anniversary update. They must stay at the end of the vtable.
	virtual void DrawTexturedRectAdd(int x0, int y0, int x1, int y1) { TexturedRect(x0, y0, x1, y1, true); }
	virtual void SetSupportsEsc(bool) {}
	virtual int GetFontBlur(vgui2::HFont) { return 0; }
	virtual bool IsAdditive(vgui2::HFont font) { return Font_IsAdditive((int)font); }
	virtual void SetProportionalBase(int, int) {}
	virtual void GetHDProportionalBase(int &width, int &height)
	{
		width = 1280;
		height = 720;
	}
	virtual void SetHDProportionalBase(int, int) {}

	void Char(int ch, bool additive)
	{
		if (!Font_Tall(m_Font))
			return;

		const Glyph *glyph = GetGlyph(m_Font, ch);

		if (glyph->page >= 0)
		{
			float x = (float)(m_TextX + g_Paint.tx + glyph->a);
			float y = (float)(m_TextY + g_Paint.ty);
			Quad(g_Pages[glyph->page].texnum, x, y, x + glyph->b, y + glyph->tall,
			    glyph->s0, glyph->t0, glyph->s1, glyph->t1, m_TextColor, additive || Font_IsAdditive(m_Font));
		}

		m_TextX += glyph->a + glyph->b + glyph->c;
	}

	vgui2::HCursor m_Cursor = vgui2::dc_none;
	bool m_NeedMouse = false;
	bool m_NeedKB = false;
	bool m_IgnoreMouseVisCalc = false;

private:
	static void SetColor(unsigned char *out, int r, int g, int b, int a)
	{
		out[0] = (unsigned char)r;
		out[1] = (unsigned char)g;
		out[2] = (unsigned char)b;
		out[3] = (unsigned char)a;
	}

	static void CopyBGRA(unsigned char *out, const unsigned char *in)
	{
		out[0] = in[2];
		out[1] = in[1];
		out[2] = in[0];
		out[3] = in[3];
	}

	static vgui2::SurfacePlat *MinimizedPlat() { return reinterpret_cast<vgui2::SurfacePlat *>(1); }

	void TexturedRect(int x0, int y0, int x1, int y1, bool additive)
	{
		Texture *tex = GetTexture(m_Texture);
		if (tex && tex->texnum)
		{
			Quad(tex->texnum, (float)(x0 + g_Paint.tx), (float)(y0 + g_Paint.ty), (float)(x1 + g_Paint.tx), (float)(y1 + g_Paint.ty),
			    0, 0, 1, 1, m_Color, additive);
		}
	}

	void SchemeTraverse(vgui2::VPANEL panel, bool force)
	{
		for (int i = 0; i < vgui2::ipanel()->GetChildCount(panel); i++)
		{
			vgui2::VPANEL child = vgui2::ipanel()->GetChild(panel, i);
			if (force || vgui2::ipanel()->IsVisible(child))
				SchemeTraverse(child, force);
		}
		vgui2::ipanel()->PerformApplySchemeSettings(panel);
	}

	void ThinkTraverse(vgui2::VPANEL panel)
	{
		vgui2::ipanel()->Think(panel);
		for (int i = 0; i < vgui2::ipanel()->GetChildCount(panel); i++)
		{
			vgui2::VPANEL child = vgui2::ipanel()->GetChild(panel, i);
			if (vgui2::ipanel()->IsVisible(child))
				ThinkTraverse(child);
		}
	}

	void LayoutTraverse(vgui2::VPANEL panel)
	{
		vgui2::ipanel()->Solve(panel);
		for (int i = 0; i < vgui2::ipanel()->GetChildCount(panel); i++)
		{
			vgui2::VPANEL child = vgui2::ipanel()->GetChild(panel, i);
			if (vgui2::ipanel()->IsVisible(child))
				LayoutTraverse(child);
		}
	}

	vgui2::VPANEL m_Embedded = 0;
	vgui2::VPANEL m_Restricted = 0;
	std::vector<vgui2::VPANEL> m_Popups;
	unsigned char m_Color[4] = { 255, 255, 255, 255 };
	unsigned char m_TextColor[4] = { 255, 255, 255, 255 };
	int m_TextX = 0, m_TextY = 0;
	int m_Font = 0;
	int m_Texture = 0;
	char m_Language[64];
};

CSurface *g_Surface;
} // namespace

vgui2::ISurface *Surface_Create(const vgui2_engine_t *engine)
{
	g_Engine = engine;
	if (!g_Surface)
		g_Surface = new CSurface();
	return g_Surface;
}

void Surface_SetEmbeddedPanel(vgui2::VPANEL panel)
{
	g_Surface->SetEmbeddedPanel(panel);
}

void Surface_SetScreenSize(int wide, int tall)
{
	g_Screen[0] = wide;
	g_Screen[1] = tall;
}

int Surface_CursorType()
{
	if (g_Surface->m_NeedMouse && g_Surface->m_Cursor == vgui2::dc_none)
		return (int)vgui2::dc_arrow;

	return (int)g_Surface->m_Cursor;
}

bool Surface_IsVisibleChild(vgui2::VPANEL panel, vgui2::VPANEL parent)
{
	bool child = false;

	while (panel)
	{
		if (!vgui2::ipanel()->IsVisible(panel))
			return false;
		panel = vgui2::ipanel()->GetParent(panel);
		child = child || panel == parent;
	}

	return child;
}

bool Surface_HasPopup(vgui2::VPANEL parent)
{
	if (!g_Surface)
		return false;

	for (int i = 0; i < g_Surface->GetPopupCount(); i++)
	{
		if (Surface_IsVisibleChild(g_Surface->GetPopup(i), parent))
			return true;
	}

	return false;
}

bool Surface_NeedMouse()
{
	return g_Surface->m_NeedMouse;
}

void Surface_SetIgnoreMouseVisCalc(bool state)
{
	g_Surface->m_IgnoreMouseVisCalc = state;
}

int Surface_DrawCharacter(int x, int y, int ch, int r, int g, int b, unsigned int font, bool additive)
{
	g_Paint = { 0, 0, { 0, 0, g_Screen[0], g_Screen[1] } };
	g_Surface->DrawSetTextFont(font);
	g_Surface->DrawSetTextPos(x, y);
	g_Surface->DrawSetTextColor(r, g, b, 255);
	g_Surface->Char(ch, additive);
	return g_Surface->GetCharacterWidth(font, ch);
}
