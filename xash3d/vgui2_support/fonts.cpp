#include <windows.h>
#include <math.h>
#include <string.h>
#include <unordered_map>
#include "fonts.h"

namespace
{
struct Range
{
	HFONT handle;
	int low, high;
	int tall, ascent;
	int blur, scanlines;
	bool additive;
};

std::vector<std::vector<Range>> g_Fonts(1); // font 0 is invalid
HDC g_DC;

// layout asks for the width of every character on every frame
std::unordered_map<unsigned long long, ABC> g_Widths;

HDC GetDC_()
{
	if (!g_DC)
		g_DC = CreateCompatibleDC(nullptr);
	return g_DC;
}

const Range *FindRange(int font, int ch)
{
	if (font <= 0 || font >= (int)g_Fonts.size() || g_Fonts[font].empty())
		return nullptr;

	for (const Range &r : g_Fonts[font])
	{
		if (ch >= r.low && ch <= r.high)
			return &r;
	}

	return &g_Fonts[font].front();
}

void Widen(const char *in, wchar_t *out, int size)
{
	if (!MultiByteToWideChar(CP_UTF8, 0, in, -1, out, size))
		out[0] = 0;
	out[size - 1] = 0;
}
// The "blur" and "scanlines" scheme keys, used for the glow of the custom HUD digits
void ApplyEffects(std::vector<unsigned char> &alpha, int wide, int tall, int blur, int scanlines)
{
	if (blur > 0)
	{
		float sigma = 0.683f * blur;
		std::vector<float> weight(blur * 2 + 1);
		float sum = 0;
		for (int i = 0; i <= blur * 2; i++)
			sum += weight[i] = expf(-(float)((i - blur) * (i - blur)) / (2 * sigma * sigma));
		for (float &w : weight)
			w /= sum;

		std::vector<unsigned char> temp(alpha.size());
		for (int pass = 0; pass < 2; pass++)
		{
			for (int y = 0; y < tall; y++)
			{
				for (int x = 0; x < wide; x++)
				{
					float value = 0;
					for (int i = -blur; i <= blur; i++)
					{
						int sx = pass == 0 ? x + i : x;
						int sy = pass == 0 ? y : y + i;
						if (sx >= 0 && sx < wide && sy >= 0 && sy < tall)
							value += weight[i + blur] * alpha[sy * wide + sx];
					}
					temp[y * wide + x] = (unsigned char)(value + 0.5f);
				}
			}
			alpha.swap(temp);
		}
	}

	if (scanlines >= 2)
	{
		for (int y = 0; y < tall; y++)
		{
			if (y % scanlines == 0)
				continue;
			for (int x = 0; x < wide; x++)
				alpha[y * wide + x] = (unsigned char)(alpha[y * wide + x] * 0.7f);
		}
	}
}
} // namespace

int Font_Create()
{
	g_Fonts.emplace_back();
	return (int)g_Fonts.size() - 1;
}

bool Font_AddGlyphSet(int font, const char *name, int tall, int weight,
    bool italic, bool underline, bool strikeout, bool symbol, bool antialias, int lowRange, int highRange,
    int blur, int scanlines, bool additive)
{
	if (font <= 0 || font >= (int)g_Fonts.size() || !name)
		return false;

	wchar_t wname[LF_FACESIZE];
	Widen(name, wname, LF_FACESIZE);

	// Marlett is a symbol font even when the scheme doesn't say so
	if (!_stricmp(name, "Marlett"))
		symbol = true;

	HFONT handle = CreateFontW(tall, 0, 0, 0, weight, italic, underline, strikeout,
	    symbol ? SYMBOL_CHARSET : DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
	    antialias ? ANTIALIASED_QUALITY : NONANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, wname);
	if (!handle)
		return false;

	TEXTMETRICW tm {};
	SelectObject(GetDC_(), handle);
	GetTextMetricsW(GetDC_(), &tm);

	if (lowRange == 0 && highRange == 0)
		highRange = 0xFFFF;

	g_Widths.clear();
	blur = blur < 0 ? 0 : blur > 16 ? 16 : blur;
	g_Fonts[font].push_back({ handle, lowRange, highRange, (int)tm.tmHeight, (int)tm.tmAscent, blur, scanlines, additive });
	return true;
}

bool Font_AddCustomFile(const char *path)
{
	wchar_t wpath[MAX_PATH];
	Widen(path, wpath, MAX_PATH);
	return AddFontResourceExW(wpath, FR_PRIVATE, nullptr) > 0;
}

int Font_Tall(int font)
{
	const Range *r = FindRange(font, 'A');
	return r ? r->tall : 0;
}

int Font_Ascent(int font)
{
	const Range *r = FindRange(font, 'A');
	return r ? r->ascent : 0;
}

bool Font_IsAdditive(int font)
{
	const Range *r = FindRange(font, 'A');
	return r && r->additive;
}

void Font_CharABC(int font, int ch, int &a, int &b, int &c)
{
	a = b = c = 0;
	const Range *r = FindRange(font, ch);
	if (!r)
		return;

	unsigned long long key = ((unsigned long long)(unsigned int)font << 32) | (unsigned int)ch;
	auto it = g_Widths.find(key);

	if (it == g_Widths.end())
	{
		SelectObject(GetDC_(), r->handle);

		ABC abc {};
		if (!GetCharABCWidthsW(GetDC_(), ch, ch, &abc))
		{
			// Not a TrueType font
			wchar_t wch = (wchar_t)ch;
			SIZE size {};
			GetTextExtentPoint32W(GetDC_(), &wch, 1, &size);
			abc = { 0, (UINT)size.cx, 0 };
		}

		// room for the blur around the letter, the advance stays the same
		abc.abcA -= r->blur;
		abc.abcB += r->blur * 2;
		abc.abcC -= r->blur;

		it = g_Widths.emplace(key, abc).first;
	}

	a = it->second.abcA;
	b = it->second.abcB;
	c = it->second.abcC;
}

bool Font_Rasterize(int font, int ch, GlyphBitmap &out)
{
	const Range *r = FindRange(font, ch);
	if (!r)
		return false;

	int a, b, c;
	Font_CharABC(font, ch, a, b, c);
	if (b <= 0 || r->tall <= 0 || b > 256 || r->tall > 256)
		return false;

	BITMAPINFO bmi {};
	bmi.bmiHeader.biSize = sizeof(bmi.bmiHeader);
	bmi.bmiHeader.biWidth = b;
	bmi.bmiHeader.biHeight = -r->tall; // top-down
	bmi.bmiHeader.biPlanes = 1;
	bmi.bmiHeader.biBitCount = 32;
	bmi.bmiHeader.biCompression = BI_RGB;

	unsigned char *bits = nullptr;
	HDC dc = GetDC_();
	HBITMAP bitmap = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, (void **)&bits, nullptr, 0);
	if (!bitmap)
		return false;

	HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
	SelectObject(dc, r->handle);
	memset(bits, 0, b * r->tall * 4);
	SetTextColor(dc, RGB(255, 255, 255));
	SetBkMode(dc, TRANSPARENT);

	wchar_t wch = (wchar_t)ch;
	TextOutW(dc, -a, 0, &wch, 1);
	GdiFlush();

	out.wide = b;
	out.tall = r->tall;
	out.rgba.resize(b * r->tall * 4);

	std::vector<unsigned char> alpha(b * r->tall);
	for (int i = 0; i < b * r->tall; i++)
		alpha[i] = bits[i * 4 + 1]; // green channel = coverage
	ApplyEffects(alpha, b, r->tall, r->blur, r->scanlines);

	for (int i = 0; i < b * r->tall; i++)
	{
		out.rgba[i * 4 + 0] = 255;
		out.rgba[i * 4 + 1] = 255;
		out.rgba[i * 4 + 2] = 255;
		out.rgba[i * 4 + 3] = alpha[i];
	}

	SelectObject(dc, oldBitmap);
	DeleteObject(bitmap);
	return true;
}
