#include "font.h"
#include <stdexcept>
#include <bit>

class FTC : public ck::FontTextureCreator
{
	using super = ck::FontTextureCreator;
public:
	FTC(uint32_t width, IDirect3DDevice9* dev) 
		: super(width,width,2), _dev(dev)
	{}

	void* newTexture() override
	{
		IDirect3DTexture9* pTex = nullptr;
		if (SUCCEEDED(_dev->CreateTexture(_width, _width, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &pTex, 0)))
			return pTex;
		else
			throw std::runtime_error("Failed to create font texture!");
	}

	void perchar(const ck::Font& fnt, const Char& c, const ck::Font::DataPtr& d, void* texture)
	{
		using namespace ck;

		auto pTex = (IDirect3DTexture9*)texture;
		D3DLOCKED_RECT rcLocked;
		RECT rc{ c.x, c.y ,c.x + c.width, c.y + c.height };
		if (SUCCEEDED(pTex->LockRect(0, &rcLocked, &rc, 0)))
		{
			for (int y = 0; y < c.height; y++)
			{
				DWORD* pRow = (DWORD*)((BYTE*)rcLocked.pBits + y * rcLocked.Pitch);
				for (int x = 0; x < c.width; x++)
				{
					auto co = d.get(x, y);
					pRow[x] = D3DCOLOR_ARGB(ca(co), cr(co), cg(co), cb(co));
				}
			}

			pTex->UnlockRect(0);
		}
	}
private:
	IDirect3DDevice9* _dev;
};

bool CFont::load(const char* filename, IDirect3DDevice9* dev)
{
	if (!_fnt.load(filename))
		return false;
	auto size = FTC::estimate(_fnt, 2);
	if (size < 128)
		size = 128;
	else if (size < 256)
		size = 256;
	else
		size = FTC::estimate(_fnt, 2, 128, 2048);

	ck::FontTexture ft;
	FTC ftc(size, dev);
	if (!ftc.start(_fnt, ft))
		return false;

	clear();

	_pages.reserve(ft.pages().size());
	for (auto& it : ft.pages())
	{
		_pages.push_back((IDirect3DTexture9*)it);
	}

	const double fsize = (double)size;
	Char chr;
	_chrs.reserve(ft.chrs().size());
	for (auto& it : ft.chrs())
	{
		chr = it;
		chr.page == it.page;
		chr.u0 = it.x / fsize;
		chr.v0 = it.y / fsize;
		chr.u1 = (it.x + it.width) / fsize;
		chr.v1 = (it.y + it.height) / fsize;
		_chrs.push_back(chr);
		_map[it.code] = &_chrs.back();
	}
}

void CFont::clear()
{
	_chrs.clear();
	_map.clear();
	for (auto& it : _pages)
	{
		it->Release();
	}
	_pages.clear();
}

static constexpr CFont::Char LT{ '\t' };
static constexpr CFont::Char L0{ '\0' };
static constexpr CFont::Char LN{ '\n' };

const CFont::Char& CFont::c(char32_t c) const
{
	if (c == LT.code)
		return LT;
	else if (c == LN.code)
		return LN;
	else if (c == L0.code)
		return L0;
	auto it = _map.find(c);
	if (it == _map.end())
		return _chrs.front();
	return *it->second;
}

template<typename C>
inline CFont::CharPtrList __cs(const CFont& f, const C* str)
{
	CFont::CharPtrList ret;
	if (!str)
		return ret;
	const auto len = std::char_traits<C>::length(str);
	ret.reserve(len);
	for (int i = 0;i < (int)len;++i) {
		ret.push_back(&f.c(str[i]));
	}
	return ret;
}

CFont::CharPtrList& CFont::cs(const char32_t* cstr) const
{
	return __cs<char32_t>(*this,cstr);
}

void CFontDrawer::setFont(CFont* fnt) {
	_fnt = fnt;
}

void CFontDrawer::perchar(int x, int y, const CFont::Char* chr, IDirect3DTexture9* tex) const
{
}
