#include "subtitle.h"
#include <fstream>
#include <fenv.h>
#include <lz4xx.h>

using namespace ck::bio;

static std::vector<std::string> split(const std::string& str, const std::string& sep)
{
	std::vector<std::string> ret;
	size_t left = 0, right = 0;
	do {
		right = str.find(sep, left);
		if (right == str.npos)
			right = str.size();
		auto t = str.substr(left, right - left);
		trim(t);
		if (!t.empty()) ret.emplace_back(std::move(t));
		left = right + 1;
	} while (right < str.size());
	return ret;
}

struct reader_line
{
	static constexpr auto SZ = 32;
public:
	reader_line(ireader* rd) 
		: rd(rd), cur(0) 
	{}
	bool readline(std::string& out)
	{
		out.clear();
		bool eof = false, lf = false;
		while (!lf)
		{
			auto rem = SZ - cur;
			if (rem == 0)	// tmp被填满且没有换行符
			{
				out.append(tmp, tmp + SZ);
				cur = 0; rem = SZ;
			}

			auto len = rd->read((uint8_t*)tmp + cur, rem);
			if (len == 0)	// 读完了
			{
				eof = true;
				out.append(tmp, tmp + cur);
				cur = 0;
				break;
			}
			cur += len;

			for (uint32_t i = 0;i < cur && !lf;++i)
			{
				if (tmp[i] != '\n')
					continue;
				// 遇到换行符
				out.append(tmp, tmp + i);
				cur -= i + 1;
				memcpy(tmp, tmp + i + 1, cur);
				lf = true;
			}
		}
		// 删除win换行中的'\r'
		if (!out.empty() && out.back() == '\r')
			out.pop_back();
		return !out.empty() || !eof;
	}
private:
	ireader* rd;
	uint8_t tmp[SZ]{ 0 };
	uint32_t cur = 0;
};

template<class Rd>
static inline void load(CSubtitle& that, Rd& _rd)
{
	that.d.clear();
	std::string line;

	size_t end_idx = 0;
	CSubtitle::range rg{ 0,0 };
	bool got_time = false;
	reader_line rd(&_rd);
	int old_mode = fegetround();
	fesetround(FE_TONEAREST);
	while (rd.readline(line))
	{
		if (line.empty())
			continue;
		auto lead = line.front();
		if (lead == '%')	// 时间
		{
			line.erase(0, 1);
			auto s = split(line, ":");
			if (s.size() != 2)
				continue;
			rg.min = std::stod(s[0], &end_idx);
			rg.max = std::stod(s[1], &end_idx);
			if (rg.min == rg.max)
				continue;
			if (rg.min > rg.max)
				std::swap(rg.min, rg.max);
			got_time = true;
		}
		else if (lead == '>' && got_time)	// 文本
		{
			line.erase(0, 1);
			trim(line);
			std::wstring str;
			u8_to_wide(line.c_str(), str);
			that.d.emplace_back(std::make_pair(rg, str));
			got_time = false;
		}
		else if (lead == '@')	// 属性
		{
			line.erase(0, 1);
			auto s = split(line, ":");
			if (s.size() != 2)
				continue;
			auto& k = s[0], & v = s[1];
			trim(k); trim(v);
			if (k.empty() || v.empty())
				continue;
			that.props[k] = v;
		}
	}
	fesetround(old_mode);
}

bool CSubtitle::open(const std::string& file)
{
	std::ifstream fi(file);
	if (!fi.is_open())
		return false;
	auto rd = make_reader(fi);
	::load(*this, rd);
	return true;
}

bool CSubtitle::load(const uint8_t* buf, size_t size)
{
	if (!buf || size < 1)
		return false;
	auto rd = make_reader(buf, size);
	::load(*this, rd);
	return true;
}

void CSubtitle::clear()
{
	d.clear();
}

bool CSubtitle::fetch(double progress, std::vector<std::wstring*>& out)
{
	out.clear();
	for (auto& it : d)
	{
		if (it.first.between(progress))
			out.push_back(&it.second);
	}
	return !out.empty();
}

std::string CSubtitle::prop(const std::string& key) const
{
	auto iter = props.find(key);
	if (iter != props.end())
		return iter->second;
	return "";
}

void CSubtitleDrawer::attach(CFontDrawer* dwr)
{
	_dwr = dwr;
}

void CSubtitleDrawer::setAlign(int align)
{
	_opt.align = align;
}

void CSubtitleDrawer::setBox(const Box& box)
{
	_box = box;
}

void CSubtitleDrawer::setRect(const RECT& rc) {
	_box = { rc.left,rc.top,rc.right - rc.left,rc.bottom - rc.top };
}

void CSubtitleDrawer::begin()
{
	_strs.clear();
	auto fnt = _dwr->font();
	if (fnt) _line_height = fnt->header().lineHeight;
}

void CSubtitleDrawer::add(const std::wstring* str, float opacity)
{
	_strs.push_back({ opacity, str });
}

void CSubtitleDrawer::end(int flags)
{
	using AL = ck::FontDrawer::Align;
	const auto count = _strs.size();
	if (!_dwr || count < 1)
		return;

	int y = _box.y, h = 0;
	Box box_total{ INT_MAX,0,0,0 };
	if (_opt.align & AL::AL_BOTTOM)
		std::reverse(_strs.begin(), _strs.end());

	float max_opacity = 0;
	std::list<std::pair<float,ck::FontDrawer::CharPtrList>> list;
	_dwr->beginDraw();
	for (int i = 0;i < count;++i)
	{
		const auto opacity = _strs[i].first;
		const auto str = _strs[i].second;
		//if(h > _line_height * 4)	// 最多显示4行, 粗略的, _line_height 比实际上的行高可能要大
			//break;
		max_opacity = std::max(max_opacity, opacity);
		auto chrs = _dwr->cs(str->c_str());
		auto box = _dwr->draw(chrs, true, _box.x, y, _box.w, _box.h, _opt);
		list.emplace_back(std::make_pair(opacity, std::move(chrs)));

		if(_opt.align & AL::AL_BOTTOM)
			y -= box.h;
		else
			y += box.h;
		h += box.h;
		if (flags & FL_BKG)
		{
			box.x -= 5;
			box.w += 10;
			if (_opt.align & AL::AL_BOTTOM)
			{
				if (i == count - 1/* || h + box.h > _line_height * 4*/)	// 顶部行
				{
					box.y -= 5;
					box.h += 5;
					box_total.y = box.y;
				}
				if (i == 0)	// 底部行
				{
					box.h += 5;
					box_total.h = box.y + box.h;
				}
			}
			else
			{
				if (i == 0/* || h + box.h > _line_height * 4*/)	// 顶部行
				{
					box.y -= 5;
					box.h += 5;
					box_total.y = box.y;
				}
				if (i == count - 1)	// 底部行
				{
					box.h += 5;
					box_total.h = box.y + box.h;
				}
			}

			if (!(flags & FL_BKG_TOTAL))
				_dwr->drawBackground(box, ck::argb(round(opacity * 0x44), 0, 0, 0));
			else
			{
				box_total.x = std::min(box_total.x, box.x);
				box_total.w = std::max(box_total.w, box.w);
			}
		}
	}
	// 整体背景
	if ((flags & FL_BKG) && (flags & FL_BKG_TOTAL))
	{
		box_total.h -= box_total.y;
		_dwr->drawBackground(box_total, ck::argb(round(max_opacity * 0x44), 0, 0, 0));
	}
	y = _box.y;
	// 最后绘制文本
	for (auto &it : list)
	{
		_dwr->setColor(ck::argb(round(it.first * 0xff), 0xff, 0xff, 0xff));
		auto box = _dwr->draw(it.second, false, _box.x, y, _box.w, _box.h, _opt);
		if (_opt.align & AL::AL_BOTTOM)
			y -= box.h;
		else
			y += box.h;
	}

	_dwr->endDraw();
}
