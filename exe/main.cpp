#include "inject.h"

int main()
{
	return doInject("Vietnam.dll", "Vietnam.bin") ? 0 : 1;
}