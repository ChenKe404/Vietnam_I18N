#include "font.h"
#include <stdexcept>
#include <d3dx9core.h>
#include <bit>

static inline D3DCOLOR to_d3dcolor(ck::font::color clr) {
	using namespace ck::font;
	return D3DCOLOR_ARGB(
		ca(clr), cr(clr),
		cg(clr), cb(clr)
	);
}

static inline void fill_texture(
	IDirect3DTexture9* tex,
	D3DCOLOR clr
)
{
	D3DSURFACE_DESC desc;
	tex->GetLevelDesc(0, &desc);
	D3DLOCKED_RECT r;
	tex->LockRect(0, &r, NULL, 0);
	auto p = (DWORD*)r.pBits;
	for (int y = 0; y < desc.Height; ++y)
	{
		auto row = (DWORD*)((BYTE*)p + y * r.Pitch);
		for (int x = 0; x < desc.Width; ++x)
			row[x] = clr;
	}
	tex->UnlockRect(0);
}

class FTC : public ck::font::TextureCreator
{
	using super = ck::font::TextureCreator;
public:
	FTC(uint32_t width, IDirect3DDevice9* dev)
		: super(width, width, 2), _dev(dev),
		_b32(true), _transparent(0)
	{
	}

	bool start(
		const ck::font::File& fnt,  // 字体
		ck::font::Texture& out
	)
	{
		auto& hdr = fnt.header();
		_b32 = hdr.flag & ck::font::FL_BIT32;
		_transparent = hdr.transparent;
		return super::create(fnt, out);;
	}

	void* newTexture() override
	{
		IDirect3DTexture9* pTex = nullptr;
		if (SUCCEEDED(_dev->CreateTexture(_width, _width, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &pTex, 0)))
			return pTex;
		else
			throw std::runtime_error("Failed to create font texture!");
	}

	void perchar(const ck::font::File& fnt, const Char& c, const ck::font::DataPtr& d, void* texture)
	{
		using namespace ck::font;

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
					if(!_b32 && co == _transparent)
						pRow[x] = D3DCOLOR_ARGB(0,0,0,0);
					else
						pRow[x] = D3DCOLOR_ARGB(ca(co), cr(co), cg(co), cb(co));
				}
			}

			pTex->UnlockRect(0);
		}
	}
private:
	IDirect3DDevice9* _dev;
	bool _b32;
	ck::font::color _transparent;
};

ck::font::File& CFont::get()
{
	return _fnt;
}

bool CFont::open(const char* filename, IDirect3DDevice9* dev)
{
	if (!_fnt.open(filename))
		return false;
	return load(dev);
}

bool CFont::load(const uint8_t* buf, size_t size, IDirect3DDevice9* dev)
{
	if (!_fnt.load(buf, size))
		return false;
	return load(dev);
}

bool CFont::valid() const {
	return _fnt.valid();
}

const ck::font::Header& CFont::header() const
{
	return _fnt.header();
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

uint32_t CFont::pageSize() const
{
	return _pageSize;
}

const CFont::CharList& CFont::chrs() const
{
	return _chrs;
}

const std::vector<IDirect3DTexture9*>& CFont::pages() const
{
	return _pages;
}

int CFont::id(char32_t c) const
{
	auto it = std::lower_bound(_chrs.begin(), _chrs.end(), c, [](auto& chr, char32_t c) {
		return chr.code > c;
	});
	if (it != _chrs.end() && it->code == c) {
		return it - _chrs.begin();
	}
	return 0;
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

CFont::CharPtrList CFont::cs(const char32_t* cstr) const
{
	return __cs<char32_t>(*this,cstr);
}

bool CFont::load(IDirect3DDevice9* dev)
{
	auto size = FTC::estimate(_fnt, 2);
	if (size < 128)
		size = 128;
	else if (size < 256)
		size = 128;
	else
		size = FTC::estimate(_fnt, 2, 128, 2048);
	if (size == 256)	// 不能用256, 如果用256尺寸的字体纹理, 游戏不知道会做什么, 导致字体绘制会出现问题
		size = 512;
	_pageSize = size;

	ck::font::Texture ft;
	FTC ftc(size, dev);
	if (!ftc.start(_fnt, ft))
		return false;

	clear();

	int num = 0;
	_pages.reserve(ft.pages().size());
	for (auto& it : ft.pages())
	{
		_pages.push_back((IDirect3DTexture9*)it);
		++num;
	}

	const double fsize = (double)size;
	_chrs = ft.chrs();

	for (auto& it : _chrs)
	{
		_map[it.code] = &it;
	}
	return true;
}

bool CFontDrawer::ready() const
{
	return _fnt && _spt && _dev;
}

bool CFontDrawer::initialize(IDirect3DDevice9* device)
{
	_dev = device;
	if (SUCCEEDED(_dev->CreateTexture(32, 32, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &_tex_bkg, 0)))
		fill_texture(_tex_bkg, D3DCOLOR_ARGB(0xFF, 0xFF, 0xFF, 0xFF));
	return SUCCEEDED(D3DXCreateSprite(_dev, &_spt));
}

void CFontDrawer::setFont(CFont* fnt)
{
	_fnt = fnt;
	super::setFont(&_fnt->get());
}

CFont* CFontDrawer::font() const {
	return _fnt;
}

void CFontDrawer::setColor(ck::font::color color)
{
	_color = to_d3dcolor(color);
}

bool CFontDrawer::beginDraw()
{
	DWORD state = 0;
	_dev->GetRenderState(D3DRS_ZENABLE, &state);
	_state.zEnable = state;
	_dev->GetRenderState(D3DRS_ZWRITEENABLE, &state);
	_state.zWriteeable = state;
	return SUCCEEDED(_spt->Begin(
		D3DXSPRITE_ALPHABLEND | 
		D3DXSPRITE_SORT_DEPTH_FRONTTOBACK
	));
}

void CFontDrawer::endDraw()
{
	_spt->End();
	_dev->SetRenderState(D3DRS_ZENABLE, _state.zEnable);
	_dev->SetRenderState(D3DRS_ZWRITEENABLE, _state.zWriteeable);
}

ck::font::CharPtrArray CFontDrawer::cs(const wchar_t* text)
{
	std::u32string u32;
	ck::Text::u16to32(u32, text);
	auto chrs = _fnt->cs(u32.c_str());
	return { chrs.begin(),chrs.end() };
}

ck::font::Box CFontDrawer::draw(
	const CharPtrArray& chrs,
	bool measure,
	int x, int y, int w, int h,
	const Options& opts
) const
{
	if (!measure)
		return super::draw(chrs, x, y, w, h, opts);
	else
	{
		auto box = super::measure(chrs, w, h, opts);
		box.x += x; box.y += y;
		return box;
	}
}

void CFontDrawer::drawBackground(
	const Box& box,
	ck::font::color color
)
{
	if (!_tex_bkg)
		return;
	D3DXVECTOR3 pos(box.x, box.y, 0);
	D3DXVECTOR2 center{ pos.x,pos.y }, scale(box.w / 32.0f, box.h / 32.0f);
	D3DXMATRIX mat;
	D3DXMatrixTransformation2D(&mat, &center, 0.0f, &scale, NULL, 0, NULL );

	RECT rc = { 0,0,32,32 };
	_spt->SetTransform(&mat);
	_spt->Draw(_tex_bkg, &rc, nullptr, &pos, color);
	D3DXMatrixIdentity(&mat);
	_spt->SetTransform(&mat);
}

void CFontDrawer::perchar(int x, int y, const CFont::Char* chr, IDirect3DTexture9* tex) const
{
	auto& c = *chr;
	RECT rc = { 
		c.x, c.y, 
		c.x + c.width, c.y + c.height
	};
	D3DXVECTOR3 pos(x, y, 0);
	_spt->Draw(tex, &rc, nullptr, &pos, _color);
}
