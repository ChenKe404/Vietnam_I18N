#ifndef MY_SUBTITLE_H
#define MY_SUBTITLE_H

#include <set>

namespace ck
{
namespace bio
{
	struct ireader;
}
}

class CSubtitle
{
public:
	struct range {
		double min, max;

		inline bool between(double v) const {
			return min <= v && v <= max;
		}
		inline bool operator ==(const range& o) const {
			return min == o.min && max == o.max;
		}
		inline bool operator <(const range& o) const {
			return min < o.min || (min == o.min && max < o.max);
		}
	};
public:
	bool open(const std::string& file);
	bool load(const uint8_t* buf, size_t size);
	void clear();
	bool fetch(double progress, std::vector<std::wstring*>& out);
	// 判断是否存在指定标签
	bool tag(const std::string& tag) const;
	// 获取字幕属性
	std::string prop(const std::string& key) const;
private:
	std::set<std::string> tags;
	std::map<std::string, std::string> props;
	std::vector<std::pair<range, std::wstring>> d;
	template<class Rd>
	friend void load(CSubtitle& that, Rd& rd);
};

class CSubtitleDrawer
{
public:
	enum Flag {
		FL_BKG = 1 << 0,	// 是否启用背景
		FL_BKG_TOTAL = 1 << 1	// 是否绘制整体背景
	};
public:
	void attach(CFontDrawer* dwr);
	// 设置对齐
	void setAlign(int align);
	// 限定字幕的绘制区域
	void setBox(const Box& box);
	void setRect(const RECT& rc);

	void begin();
	// 加入文本
	void add(const std::wstring* str, float opacity = 1);
	// 绘制
	// 不透明度 0-1
	void end(int flags = 0);
private:
	CFontDrawer* _dwr = nullptr;
	std::vector<std::pair<float,const std::wstring*>> _strs;
	ck::font::Drawer::Options _opt;
	Box _box;
	int _line_height = 0;
};

#endif //! MY_SUBTITLE_H