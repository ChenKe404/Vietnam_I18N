#ifndef MY_SUBTITLE_H
#define MY_SUBTITLE_H

class CSubtitle
{
public:
	struct range {
		double min, max;

		inline bool between(double v) const {
			return min <= v && v <= max;
		}
		inline bool operator <(const range& o) const {
			return min < o.min;
		}
	};
public:
	bool load(const std::string& file);
	void clear();
	bool fetch(double progress, std::vector<std::wstring*>& out);
private:
	std::map<range, std::wstring> d;
};

class CSubtitleDrawer
{
public:
	void attach(CFontDrawer* dwr);
	// 设置对齐
	void setAlign(int align);
	// 限定字幕的绘制区域
	void setBox(const Box& box);

	void begin();
	// 加入文本
	void add(std::wstring* str);
	// 绘制
	void end();
private:
	CFontDrawer* _dwr = nullptr;
	std::list<std::wstring*> _strs;
	ck::FontDrawer::Options _opt;
	Box _box;
};

#endif //! MY_SUBTITLE_H