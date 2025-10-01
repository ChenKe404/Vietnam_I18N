#include "common/patch.h"
#include "hook/hook.h"

struct Fetch
{
	const wchar_t* patch_Fetch_Message(int a2)
	{
		auto str = H_patch_Fetch_Message(this,a2);
		if(equal(str,L"NEW GAME"))
			return L"新游戏";
		if (equal(str, L"LOAD GAME"))
			return L"读取游戏";
		if (equal(str, L"YES"))
			return L"是";
		if (equal(str, L"NO"))
			return L"否";
		return str;
	}
	DEF_HOOKMEM(0x0056BD30, &Fetch::patch_Fetch_Message, false, H_patch_Fetch_Message)
};


void patch_text()
{
	Fetch::H_patch_Fetch_Message.rehook();
}