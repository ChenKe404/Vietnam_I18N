#include "inject.h"
#include <windows.h>
#pragma comment(linker, "/SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup")

int main()
{
	if (doInject("Vietnam.dll", "Vietnam.bin"))
		return 0;
	MessageBoxA(NULL, "Failed to start game!", "Error", MB_OK | MB_ICONERROR);
	return 1;
}