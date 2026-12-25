#include "CvGameCoreDLLPCH.h"
#include "CvGreatPersonInfo.h"

// must be included after all other headers
#include "LintFree.h"

#if defined(MOD_API_UNIFIED_YIELDS)

CvGreatPersonInfo::CvGreatPersonInfo() :
	m_iUnitClass(NO_UNITCLASS),
	m_iSpecialist(NO_SPECIALIST)
{
}

CvGreatPersonInfo::~CvGreatPersonInfo()
{
}

int CvGreatPersonInfo::GetUnitClassType() const
{
	return m_iUnitClass;
}

int CvGreatPersonInfo::GetSpecialistType() const
{
	return m_iSpecialist;
}

bool CvGreatPersonInfo::CacheResults(Database::Results& kResults, CvDatabaseUtility& kUtility)
{
	if(!CvBaseInfo::CacheResults(kResults, kUtility))
		return false;

	const char* szTextVal = NULL;

	szTextVal = kResults.GetText("Class");
	m_iUnitClass = GC.getInfoTypeForString(szTextVal, true);

	szTextVal = kResults.GetText("Specialist");
	m_iSpecialist = GC.getInfoTypeForString(szTextVal, true);

	return true;
}

GreatPersonTypes GetGreatPersonFromUnitClass(UnitClassTypes eUnitClass)
{
	std::map<UnitClassTypes, GreatPersonTypes>& kCache = GC.getUnitClassToGreatPersonCache();

	// The rows are loaded after cacheGlobals(), which only clears the tables, so build them here
	if (kCache.empty())
	{
		GC.CacheGreatPersonLookups();
	}

	if (!kCache.empty())
	{
		std::map<UnitClassTypes, GreatPersonTypes>::const_iterator it = kCache.find(eUnitClass);
		if (it != kCache.end())
		{
			return it->second;
		}

		return NO_GREATPERSON;
	}

	// No table yet (the database is not loaded): fall back to the linear scan
	for (int iI = 0; iI < GC.getNumGreatPersonInfos(); ++iI) {
		GreatPersonTypes eGreatPerson = (GreatPersonTypes) iI;

		if (GC.getGreatPersonInfo(eGreatPerson)->GetUnitClassType() == eUnitClass) {
			return eGreatPerson;
		}
	}

	return NO_GREATPERSON;
}

GreatPersonTypes GetGreatPersonFromSpecialist(SpecialistTypes eSpecialist)
{
	std::map<SpecialistTypes, GreatPersonTypes>& kCache = GC.getSpecialistToGreatPersonCache();

	// The rows are loaded after cacheGlobals(), which only clears the tables, so build them here
	if (kCache.empty())
	{
		GC.CacheGreatPersonLookups();
	}

	if (!kCache.empty())
	{
		std::map<SpecialistTypes, GreatPersonTypes>::const_iterator it = kCache.find(eSpecialist);
		if (it != kCache.end())
		{
			return it->second;
		}

		return NO_GREATPERSON;
	}

	// No table yet (the database is not loaded): fall back to the linear scan
	for (int iI = 0; iI < GC.getNumGreatPersonInfos(); ++iI) {
		GreatPersonTypes eGreatPerson = (GreatPersonTypes) iI;

		if (GC.getGreatPersonInfo(eGreatPerson)->GetSpecialistType() == eSpecialist) {
			return eGreatPerson;
		}
	}

	return NO_GREATPERSON;
}

#endif
