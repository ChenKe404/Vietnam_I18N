#include "zip.h"
#include <cstring>
#include <iostream>
#include <vector>
#include <algorithm>
#include <minizip/zip.h>
#include <minizip/unzip.h>

namespace ck
{
	using data = zipo::data;
	zipo::data::data(uint8_t* p, uint32_t size) 
		: _p(p),_size(size) 
	{}
	zipo::data::data(data&& o) noexcept {
		_move(std::forward<data>(o));
	}
	zipo::data::~data()
	{
		if (_p) delete[] _p;
	}

	const uint8_t* zipo::data::get() const {
		return _p;
	}

	uint32_t zipo::data::size() const {
		return _size;
	}

	zipo::data::operator bool() const {
		return _p != nullptr && _size != 0;
	}

	void zipo::data::operator=(data&& o) noexcept {
		_move(std::forward<data>(o));
	}

	void zipo::data::_move(data&& o) noexcept {
		if (_p) delete[] _p;
		_p = o._p;
		_size = o._size;
		o._p = nullptr;
		o._size = 0;
	}

	constexpr auto sz_buffer = 10240;
	//************ zipo ************//
	zipo::zipo(void* d, const char* password)
		: d(d), _password(password)
	{
	}

	zipo::zipo(zipo&& o) noexcept
	{
		_move(std::forward<zipo>(o));
	}

	zipo::~zipo()
	{
		if (d) unzClose(unzFile(d));
	}

	bool zipo::is_open() const
	{
		return d != nullptr;
	}

	bool zipo::exists(const char* path) const
	{
		if (!d) {
			std::cerr << "Zip not open!" << std::endl;
			return false;
		}
		return unzLocateFile(unzFile(d), path, true) == UNZ_OK;
	}

	static bool open_target(unzFile uf, const char* path, const char* password, unz_file_info& out_info)
	{
		if (unzLocateFile(uf, path, true) != UNZ_OK) {
			std::cerr << "Can't locate \"" << path << "\" in zip!" << std::endl;
			return false;
		}
		auto err = unzGetCurrentFileInfo(uf, &out_info, nullptr, 0, nullptr, 0, nullptr, 0);
		if (err != UNZ_OK) {
			std::cerr << "Can't get file info of \"" << path << "\"" << std::endl;
			return false;
		}
		if (out_info.flag & 0x0001)	// 加密的
		{
			if (password && strlen(password) > 0)
				err = unzOpenCurrentFilePassword(uf, password);
			else
			{
				std::cerr << "Password required!" << std::endl;
				return false;
			}
		}
		else	// 非加密的
			err = unzOpenCurrentFile(uf);
		if (err != UNZ_OK)
		{
			std::cerr << "Can't open file \"" << path << "\"" << std::endl;
			return false;
		}
		return true;
	}

	zipo::data zipo::read(const char* path)
	{
		if (!d) {
			std::cerr << "Zip not open!" << std::endl;
			return { nullptr, 0 };
		}
		auto uf = unzFile(d);
		unz_file_info info;
		if (!open_target(uf, path, _password, info))
			return { nullptr, 0 };

		const auto size = info.uncompressed_size;
		auto buffer = new uint8_t[size];
		int len = unzReadCurrentFile(uf, buffer, size);
		if (len < 0)
		{
			std::cerr << "Failed to reading \"" << path << "\"" << std::endl;
			unzCloseCurrentFile(uf);
			return { nullptr, 0 };
		}
		unzCloseCurrentFile(uf);

		return { buffer,(uint32_t)size };
	}

	bool zipo::read(const char* path, std::ofstream& ofs)
	{
		if (!d) {
			std::cerr << "Zip not open!" << std::endl;
			return false;
		}
		auto uf = unzFile(d);
		unz_file_info info;
		if (!open_target(uf, path, _password, info))
			return false;
		const auto count = std::max(info.uncompressed_size / sz_buffer, 1lu);
		char buffer[sz_buffer] = { 0 };
		int bytes = 0, num = 0, percent = -1;
		while ((bytes = unzReadCurrentFile(uf, buffer, sz_buffer)) > 0)
		{
			ofs.write(buffer, bytes);
			auto perc = int(num / (float)count * 100);
			if (percent != perc)
			{
				percent = perc;
				std::cout << percent << "%" << std::endl;
			}
			++num;
		}
		unzCloseCurrentFile(uf);

		return false;
	}

	bool zipo::read(const char* path, const char* filename)
	{
		std::ofstream ofs(filename, std::ios::binary);
		if (!ofs.is_open())
		{
			std::cerr << "Can't create file:" << filename << std::endl;
			return false;
		}
		auto ret = read(path, ofs);
		ofs.close();
		return ret;
	}

	void zipo::enumerate(const char* dir, std::vector<std::string>& out, bool recursion)
	{
		out.clear();
		auto zf = zipFile(d);
		if (unzGoToFirstFile(zf) != UNZ_OK)
			return;

		if (!dir) dir = "";
		std::string prefix(dir);
		std::replace(prefix.begin(), prefix.end(), '\\', '/');
		if (!prefix.empty() && prefix.back() != '/')
			prefix.push_back('/');
		
		char filename[512];
		do {
			unz_file_info info{};
			if (unzGetCurrentFileInfo(zf, &info, filename, sizeof(filename),
				nullptr, 0, nullptr, 0) == UNZ_OK) 
			{
				std::string_view full(filename);

				// 必须是以 prefix 开头的文件
				if (full.rfind(prefix, 0) == 0) {
					auto rel = full.substr(prefix.size());
					// 目录本身
					if (rel.empty() || rel.back() == '/')
						continue; 
					// 子目录
					if (!recursion && rel.find('/') != std::string::npos)
						continue;

					out.emplace_back(rel);
				}
			}
		} while (unzGoToNextFile(zf) == UNZ_OK);
	}

	void zipo::operator=(zipo&& o) noexcept
	{
		_move(std::forward<zipo>(o));
	}

	void zipo::_move(zipo&& o) noexcept
	{
		d = o.d;
		_password = o._password;
		o.d = nullptr;
		o._password = nullptr;
	}

	//************ zipc ************//
	zipc::zipc(void* d, const char* password)
		: d(d), _password(password)
	{
	}

	zipc::zipc(zipc&& o) noexcept
	{
		_move(std::forward<zipc>(o));
	}

	zipc::~zipc()
	{
		if (d) zipClose(zipFile(d), "vtkit::zip");
	}

	bool zipc::is_open() const
	{
		return d != nullptr;
	}

	static unsigned long compute_crc32(std::ifstream& ifs)
	{
		ifs.clear();
		ifs.seekg(0, ifs.beg);
		unsigned long value = 0;
		char buffer[sz_buffer] = { 0 };
		while (true)
		{
			auto size = (int)ifs.read(buffer, sz_buffer).gcount();
			value = crc32(value, (const Bytef*)buffer, size);
			if (size < sz_buffer)
				break;
		}
		return value;
	}

	static inline bool new_target(zipFile zf, const char* path, const char* password = nullptr, unsigned long crc32 = 0)
	{
		int err = ZIP_OK;
		if (password && strlen(password) > 0)
			err = zipOpenNewFileInZip3(zf, path, NULL, NULL, 0, NULL, 0, NULL, Z_DEFLATED, Z_BEST_SPEED, 0, -MAX_WBITS, DEF_MEM_LEVEL, Z_DEFAULT_STRATEGY, password, crc32);
		else
			err = zipOpenNewFileInZip(zf, path, NULL, NULL, 0, NULL, 0, NULL, Z_DEFLATED, Z_BEST_SPEED);
		if (err != ZIP_OK)
		{
			std::cerr << "Failed adding \"" << path << "\"" << std::endl;
			return false;
		}
		return true;
	}

	bool zipc::write(const char* path, uint8_t* p, uint32_t size)
	{
		if (!d) {
			std::cerr << "Zip not open!" << std::endl;
			return false;
		}
		auto zf = zipFile(d);
		if (!new_target(zf, path, _password, crc32(0, (const Bytef*)p, size)))
			return false;

		if (zipWriteInFileInZip(zf, p, size) != ZIP_OK)
			std::cerr << "Failed write to \"" << path << "\"" << std::endl;
		zipCloseFileInZip(zf);

		return true;
	}

	bool zipc::write(const char* path, std::ifstream& ifs)
	{
		if (!d) {
			std::cerr << "Zip not open!" << std::endl;
			return false;
		}
		auto zf = zipFile(d);
		if (!new_target(zf, path, _password, compute_crc32(ifs)))
			return false;

		ifs.clear();
		ifs.seekg(0, ifs.end);
		const auto count = std::max((size_t)ifs.tellg() / sz_buffer, (size_t)1);
		ifs.clear();
		ifs.seekg(0, ifs.beg);
		char buffer[sz_buffer] = { 0 };
		int bytes = 0, num = 0, percent = -1;
		do {
			bytes = (int)ifs.read(buffer, sz_buffer).gcount();
			zipWriteInFileInZip(zf, buffer, bytes);
			auto perc = int(num / (float)count * 100);
			if (percent != perc)
			{
				percent = perc;
				std::cout << percent << "%" << std::endl;
			}
			++num;
		} while (bytes == sz_buffer);
		zipCloseFileInZip(zf);

		return true;
	}

	bool zipc::write(const char* path, const char* filename)
	{
		std::ifstream ifs(filename, std::ios::binary);
		if (!ifs.is_open())
		{
			std::cerr << "Can't open file\"" << filename << "\"" << std::endl;
			return false;
		}
		auto ret = write(path, ifs);
		ifs.close();
		return ret;
	}

	void zipc::operator=(zipc&& o) noexcept
	{
		_move(std::forward<zipc>(o));
	}

	void zipc::_move(zipc&& o) noexcept
	{
		d = o.d;
		_password = o._password;
		o.d = nullptr;
		o._password = nullptr;
	}

	zipo zip_open(const char* filename, const char* password)
	{
		return { unzOpen64(filename), password };
	}

	zipc zip_create(const char* filename, const char* password)
	{
		return { zipOpen64(filename, APPEND_STATUS_CREATE),password };
	}
}
