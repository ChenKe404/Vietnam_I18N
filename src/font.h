#ifndef MY_FONT_H
#define MY_FONT_H

#include <ckfont/font_texture.h>
#include <ckfont/drawer.h>
#include <d3d9.h>

struct ID3DXSprite;

class CFont
{
public:
	using Char = ck::FontTexture::Char;
	using CharList = std::vector<Char>;
	using CharPtrList = std::vector<const Char*>;
public:
	ck::Font& get();

	bool open(const char* filename,IDirect3DDevice9*dev);
	bool load(const uint8_t* buf,size_t size,IDirect3DDevice9*dev);
	bool valid() const;
	const ck::Font::Header& header() const;
	void clear();
	uint32_t pageSize() const;
	const CharList& chrs() const;
	const std::vector<IDirect3DTexture9*>& pages() const;

	int id(char32_t) const;

	const Char& c(char32_t) const;
	CharPtrList cs(const char32_t*) const;
	CharPtrList cs(const std::u32string& s) const {
		return cs(s.c_str());
	}
private:
	bool load(IDirect3DDevice9* dev);
private:
	ck::Font _fnt;

	CharList _chrs;
	uint32_t _pageSize;	// 纹理尺寸, 正方形宽度
	std::unordered_map<char32_t, Char*> _map;
	std::vector<IDirect3DTexture9*> _pages;
	friend class CFontDrawer;
};

class CFontDrawer : ck::FontDrawer
{
	using super = ck::FontDrawer;
public:
	bool ready() const;
	bool initialize(IDirect3DDevice9* device);
	void setFont(CFont* fnt);
	CFont* font() const;
	void setColor(ck::color color);
	bool beginDraw();
	void endDraw();
	CharPtrList cs(const wchar_t* text);
	Box draw(
		const CharPtrList& chrs, bool measure,
		int x, int y, int w = -1, int h = -1,
		const Options& opts = {}
	) const;
	void drawBackground(
		const Box& box,
		ck::color color = ck::argb(0xFF, 0, 0, 0)
	);
private:
	void perchar(int x, int y, const CFont::Char* chr, IDirect3DTexture9* tex) const;
	inline void perchar(int x, int y, const ck::Font::Char* chr, const ck::Font::DataPtr& d) const override {
		auto c = (CFont::Char*)chr;
		perchar(x, y, c, _fnt->_pages[c->page]);
	}
private:
	IDirect3DDevice9* _dev = nullptr;
	ID3DXSprite* _spt = nullptr;
	CFont* _fnt;
	D3DCOLOR _color = D3DCOLOR_ARGB(255, 255, 255, 255);
	IDirect3DTexture9* _tex_bkg = nullptr;
	struct {
		bool zEnable;
		bool zWriteeable;
	} _state;
};

#endif // !MY_FONT_H