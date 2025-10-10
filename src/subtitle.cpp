#include "subtitle.h"
#include <fstream>
#include <fenv.h>

static void trim(std::string& str)
{
	while (!str.empty() && str.back() == ' ')
		str.pop_back();
	while (!str.empty() && str.front() == ' ')
		str.erase(0, 1);
}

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

bool CSubtitle::load(const std::string& file)
{
	d.clear();
	std::ifstream fi(file);
	if (!fi.is_open())
		return false;
	std::string line;

	size_t end_idx = 0;
	range rg{ 0,0 };
	bool got_time = false;
	int old_mode = fegetround();
	fesetround(FE_TONEAREST);
	while (std::getline(fi, line))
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
			u8_to_wide(line.c_str(), d[rg]);
			got_time = false;
		}
	}
	fesetround(old_mode);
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

void CSubtitleDrawer::begin()
{
	_strs.clear();
}

void CSubtitleDrawer::add(std::wstring* str)
{
	_strs.push_back(str);
}

void CSubtitleDrawer::end()
{
	if (!_dwr) return;
	int y = _box.y;
	_dwr->beginDraw();
	for (auto& it : _strs)
	{
		auto box = _dwr->draw(it->c_str(), true, 0, y, _box.w, _box.h, _opt);
		if (box.y > _box.y + box.h)	// 超出范围的不绘制
			break;
		_dwr->draw(it->c_str(), false, 0, y, _box.w, _box.h, _opt);
		y += box.h;
	}
	_dwr->endDraw();
}
