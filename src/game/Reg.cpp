#include "Reg.h"
#include <common/patch.h>

DEF_IMP(CReg::CReg(
), 0x0052E1FE)

DEF_IMP(CReg::~CReg(
), 0x0052E34D)

DEF_IMP(int CReg::create(
	HKEY, const char*, REGSAM
), 0x0052E3B5)

DEF_IMP(bool CReg::open(
	HKEY, const char*
), 0x0052E360)

DEF_IMP(bool CReg::close(
), 0x0052E20B)

DEF_IMP(bool CReg::set_value(
	const char*, int
), 0x0052E2CA)

DEF_IMP(bool CReg::set_data(
	const char*, void*, int
), 0x0052E309)

DEF_IMP(bool CReg::read_value(
	const char*, int&
), 0x0052E230)

DEF_IMP(bool CReg::read_data(
	const char*, void*, int
), 0x0052E286)