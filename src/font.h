#ifndef MY_FONT_H
#define MY_FONT_H

#include <d3d9.h>
#include <ckfont/font_texture.h>
#include <ckfont/drawer.h>

class CFont
{
public:
	//struct Char : public ck::Font::Char
	//{
	//	using super = ck::Font::Char;
	//	Char() = default;
	//	constexpr Char(char32_t c) : super{ c } {}
	//	Char(const super& c) : super(c) {}

	//	int page = 0;
	//	double u0 = 0, v0 = 0;	// 字符左上角纹理坐标
	//	double u1 = 0, v1 = 0;	// 字符右下角纹理坐标
	//};
	using Char = ck::FontTexture::Char;
	using CharList = std::vector<Char>;
	using CharPtrList = std::vector<const Char*>;
public:
	bool load(const char* filename,IDirect3DDevice9*dev);
	const ck::Font::Header& header() const;
	void clear();
	uint32_t pageSize() const;
	const CharList& chrs() const;
	const std::vector<IDirect3DTexture9*>& pages() const;

	int id(char32_t) const;

	const Char& c(char32_t) const;
	CharPtrList& cs(const char32_t*) const;
	CharPtrList& cs(const std::u32string& s) const {
		return cs(s.c_str());
	}
private:
	ck::Font _fnt;

	CharList _chrs;
	uint32_t _pageSize;
	std::unordered_map<char32_t, Char*> _map;
	std::vector<IDirect3DTexture9*> _pages;
	friend class CFontDrawer;
};

class CFontDrawer : public ck::FontDrawer
{
public:
	void setFont(CFont* fnt);
	void perchar(int x, int y, const CFont::Char* chr, IDirect3DTexture9* tex) const;
private:
	inline void perchar(int x, int y, const ck::Font::Char* chr, const ck::Font::DataPtr& d) const override {
		auto c = (CFont::Char*)chr;
		perchar(x, y, c, _fnt->_pages[c->page]);
	}
private:
	CFont* _fnt;
};

#endif // !MY_FONT_H