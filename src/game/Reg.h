#ifndef GAME_REG_H
#define GAME_REG_H

struct CReg
{
	CReg();
	~CReg();
	int create(HKEY hKey, const char* lpSubKey, REGSAM samDesired);
	bool open(HKEY hKey, const char* lpSubKey);
	bool close();
	bool set_value(const char* key, int value);
	bool set_data(const char* key, void* data, int size);
	bool read_value(const char* key, int& value);
	bool read_data(const char* key, void* data, int size);

	int field_0;
	HKEY hKey;
	const char* lpSubKey;
	int field_C;
	int field_10;
};

constexpr auto GAME_REG_SETTINGS = "SOFTWARE\\Sci Games\\Conflict Vietnam\\Device Settings";
inline bool OpenGameReg(CReg& reg) {
	return reg.open(HKEY_LOCAL_MACHINE, GAME_REG_SETTINGS);
}

#endif //! GAME_REG_H

