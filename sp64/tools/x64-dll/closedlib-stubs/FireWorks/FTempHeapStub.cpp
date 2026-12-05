#include <CvGameCoreDLLPCH.h>
#include <windows.h>
typedef unsigned int uint;
typedef unsigned char byte;
#include <FireWorks/FTempHeap.h>

static TempHeap g_tempHeap;

TempHeap* GetTempHeap()
{
	return &g_tempHeap;
}

TempHeap::TempHeap()
{
}

TempHeap::~TempHeap()
{
}

void TempHeap::Shutdown()
{
}

uint TempHeap::Startup(const uint, byte*)
{
	return 0;
}

byte* TempHeap::Allocate(const uint uiBytes)
{
	return new byte[uiBytes];
}

void TempHeap::DeAllocate(const byte* pBytes)
{
	delete[] pBytes;
}

BOOL TempHeap::OwnsAllocation(const byte*) const
{
	return TRUE;
}
