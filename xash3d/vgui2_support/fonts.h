// GDI based font rasterizer
#pragma once
#include <vector>

struct GlyphBitmap
{
	int wide = 0;
	int tall = 0;
	std::vector<unsigned char> rgba;
};

int Font_Create();
bool Font_AddGlyphSet(int font, const char *name, int tall, int weight,
    bool italic, bool underline, bool strikeout, bool symbol, bool antialias, int lowRange, int highRange,
    int blur, int scanlines, bool additive);
bool Font_IsAdditive(int font);
bool Font_AddCustomFile(const char *path);
int Font_Tall(int font);
int Font_Ascent(int font);
void Font_CharABC(int font, int ch, int &a, int &b, int &c);
bool Font_Rasterize(int font, int ch, GlyphBitmap &out);
