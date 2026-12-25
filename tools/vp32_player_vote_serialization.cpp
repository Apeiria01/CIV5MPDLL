// vp64 (32-bit clang build): PlayerVoteTypes' stream operators. The closed CvGameCoreDLLUtilWin32.lib used to provide
// them (so CvGameCoreEnumSerialization.cpp does not); when that lib is replaced by the open stubs, nothing does.
#include "CvGameCoreDLLPCH.h"

FDataStream& operator<<(FDataStream& saveTo, const PlayerVoteTypes& readFrom)
{
	const int iValue = static_cast<int>(readFrom);
	saveTo << iValue;
	return saveTo;
}
FDataStream& operator>>(FDataStream& loadFrom, PlayerVoteTypes& writeTo)
{
	int iValue;
	loadFrom >> iValue;
	writeTo = static_cast<PlayerVoteTypes>(iValue);
	return loadFrom;
}
