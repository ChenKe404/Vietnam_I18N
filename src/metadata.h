#ifndef METADTA_H
#define METADTA_H

#include <mini/ini.h>

struct metadata_img {
	uint16_t origin_w, origin_h;
};

struct metadata {
	using section = mINI::INIMap<std::string>;

	bool load(const std::string& file) {
		mINI::INIFile fi(file);
		return fi.read(d);
	}
	bool get(section& out, const std::string& name) {
		if (!d.has(name))
			return false;
		out = d[name];
		return true;
	}
	bool get(metadata_img& out, const std::string& name) {
		section s;
		if (!get(s, name))
			return false;
		auto w = std::stoi(s.get("originWidth"));
		if (w < 0) w = 0;
		auto h = std::stoi(s.get("originHeight"));
		if (h < 0) h = 0;
		out.origin_w = w;
		out.origin_h = h;
		return true;
	}
private:
	mINI::INIStructure d;
};

#endif // METADTA_H