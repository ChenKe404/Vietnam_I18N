#ifndef CK_ZIP_H
#define CK_ZIP_H

//********** ck::zipo/zipc **********//
// 简单的压缩文档 读取/创建 类, 用于在一些不是很复杂的场景使用压缩文件的特性,
// 比如需要将一些小体积的资产打包并加密的.

#include <cstdint>
#include <fstream>

namespace ck
{
	class zipo
	{
		zipo(void*, const char*);
		zipo(const zipo&) = delete;
	public:
		class data
		{
			data(uint8_t*,uint32_t);
		public:
			data() = default;
			data(const data&) = delete;
			data(data&&) noexcept;
			~data();
			const uint8_t* get() const;
			uint32_t size() const;
			operator bool() const;
			void operator=(const data&) = delete;
			void operator=(data&&) noexcept;
		private:
			void _move(data&&) noexcept;
		private:
			uint8_t* _p = nullptr;
			uint32_t _size = 0;
			friend class zipo;
		};
		zipo() = default;
		zipo(zipo&&) noexcept;
		~zipo();
		bool is_open() const;
		bool exists(const char* path) const;
		data read(const char* path);
		bool read(const char* path, std::ofstream& ofs);
		bool read(const char* path, const char* filename);
		void enumerate(const char* dir,std::vector<std::string>& out, bool recursion = false);
		void operator=(zipo&&) noexcept;
	private:
		void _move(zipo&&) noexcept;
	private:
		void* d = nullptr;
		const char* _password = nullptr;
		friend zipo zip_open(const char*, const char*);
	};

	class zipc
	{
		zipc(void*, const char*);
		zipc(const zipc&) = delete;
	public:
		zipc(zipc&&) noexcept;
		~zipc();
		bool is_open() const;
		bool write(const char* path, uint8_t* p, uint32_t size);
		bool write(const char* path, std::ifstream& ifs);
		bool write(const char* path, const char* filename);
		void operator=(zipc&&) noexcept;
	private:
		void _move(zipc&&) noexcept;
	private:
		void* d;
		const char* _password = nullptr;
		friend zipc zip_create(const char*, const char*);
	};

	zipo zip_open(const char* filename, const char* password = nullptr);
	zipc zip_create(const char* filename, const char* password = nullptr);
}

#endif // !VTKIT_ZIP_H
