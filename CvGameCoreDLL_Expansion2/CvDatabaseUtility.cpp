/*	-------------------------------------------------------------------------------------------------------
	© 1991-2012 Take-Two Interactive Software and its subsidiaries.  Developed by Firaxis Games.  
	Sid Meier's Civilization V, Civ, Civilization, 2K Games, Firaxis Games, Take-Two Interactive Software 
	and their respective logos are all trademarks of Take-Two interactive Software, Inc.  
	All other marks and trademarks are the property of their respective owners.  
	All rights reserved. 
	------------------------------------------------------------------------------------------------------- */

#include "CvGameCoreDLLPCH.h"
#include "CvDatabaseUtility.h"

// must be included after all other headers
#include "LintFree.h"

CvDatabaseUtility::CvDatabaseUtility()
{

}
//------------------------------------------------------------------------------
CvDatabaseUtility::~CvDatabaseUtility()
{
	//Remove any cached statements
	ClearResults();
}
//------------------------------------------------------------------------------
void CvDatabaseUtility::ClearResults()
{
	for(ResultsMap::const_iterator it = m_storedResults.begin(); it != m_storedResults.end(); ++it)
	{
		Database::Results* pResults = it->second;
		delete pResults;
	}

	m_storedResults.clear();
}
//------------------------------------------------------------------------------
void CvDatabaseUtility::ClearResults(const std::string& strKey)
{
	Database::Results* pResults = GetResults(strKey);
	if(pResults)
	{
		delete pResults;
		m_storedResults.erase(strKey);
	}
}
//------------------------------------------------------------------------------
Database::Results* CvDatabaseUtility::GetResults(const std::string& strKey)
{
	ResultsMap::const_iterator it = m_storedResults.find(strKey);
	if(it != m_storedResults.end())
	{
		it->second->Reset();
		return it->second;
	}

	return NULL;
}
//------------------------------------------------------------------------------
#if defined(_WIN32)
namespace
{
// The EXE registers every *.Civ5Pkg below its Assets folder (its package finder searches the folder
// recursively) without checking its version. A registered package's folder joins the file catalog, so
// an XML file there with the name of a base game database file replaces that file at every start,
// whatever the Mods menu says; that is also how a modpack brings its own database. An old modpack or
// an old copy of another mod left below Assets\DLC therefore sets up its own version of the tables
// this DLL reads, and verifying the game files does not remove it.
const char* const s_aszFiraxisPackageIDs[] =
{
	"293C1EE3-1176-44f6-AC1F-59663826DE74", // DLC_01
	"B685D5DE-7CCA-4e75-81B4-2F60754E6330", // DLC_02
	"ECF7C605-BA11-4CAC-8D80-D71306AAC471", // DLC_03
	"B3030D39-C0D8-4bc7-91B1-7AD1CAF585AB", // DLC_04
	"112C22B2-5308-42b6-B734-171CCAB3037B", // DLC_05
	"BBB0D085-A0B1-4475-B007-3E549CF3ADC3", // DLC_06
	"EA67AED5-5859-4875-BF3A-360FE9E55D1B", // DLC_07
	"7459BA32-5764-44ae-8E95-01AD0E0EFD48", // DLC_Deluxe
	"3F49DF54-68B6-44d1-A930-A168628FAA59", // DLC_SP_Maps
	"46EAEFFC-7B1D-443d-BFC8-F825DFEFB094", // DLC_SP_Maps_2
	"4255F5F7-D3AB-4e55-ACEE-4670082040ED", // DLC_SP_Maps_3
	"0E3751A1-F840-4e1b-9706-519BF484E59D", // Expansion
	"6DA07636-4123-4018-B643-6575B4EC336B", // Expansion2
	"8871E748-29A4-4910-8C57-8C99E32D0167", // Shared
	"CBE91AF6-0683-4326-BC77-58BB489E509F", // Tablet
};

struct CvContentPackage
{
	std::string strFile;         // relative to the game folder
	std::string strName;
	std::string strGameplayFile; // first database file in the package folder, empty if there is none
};

std::string WideToUtf8(const wchar_t* wszText)
{
	if(wszText == NULL)
	{
		return std::string();
	}

	const int iLength = WideCharToMultiByte(CP_UTF8, 0, wszText, -1, NULL, 0, NULL, NULL);
	if(iLength <= 1)
	{
		return std::string();
	}

	std::string strResult(iLength, '\0');
	WideCharToMultiByte(CP_UTF8, 0, wszText, -1, &strResult[0], iLength, NULL, NULL);
	strResult.resize(iLength - 1);	// drop the terminator WideCharToMultiByte wrote
	return strResult;
}

bool IsFiraxisPackageID(const std::string& strID)
{
	for(size_t i = 0; i < _countof(s_aszFiraxisPackageIDs); i++)
	{
		if(_stricmp(strID.c_str(), s_aszFiraxisPackageIDs[i]) == 0)
		{
			return true;
		}
	}
	return false;
}

// Read a small text file whole; empty on failure or if larger than cchMax.
std::string ReadWholeFile(const std::wstring& strPath, size_t cchMax)
{
	std::string strContents;

	FILE* pFile = NULL;
	if(_wfopen_s(&pFile, strPath.c_str(), L"rb") != 0 || pFile == NULL)
	{
		return strContents;
	}

	strContents.resize(cchMax);
	const size_t cbRead = fread(&strContents[0], 1, cchMax, pFile);
	fclose(pFile);
	strContents.resize(cbRead);

	return strContents;
}

// Text between the first opening tag named szTag (attributes allowed) and its closing tag.
std::string GetElementText(const std::string& strXml, const char* szTag, std::string::size_type uiFrom = 0)
{
	std::string strOpen = "<";
	strOpen += szTag;

	std::string::size_type uiStart = strXml.find(strOpen, uiFrom);
	if(uiStart == std::string::npos)
	{
		return std::string();
	}

	// Reject a longer tag that merely starts with this one, such as <NameX> for <Name>.
	const std::string::size_type uiAfter = uiStart + strOpen.size();
	if(uiAfter < strXml.size())
	{
		const char cNext = strXml[uiAfter];
		if(cNext != '>' && cNext != ' ' && cNext != '\t' && cNext != '\r' && cNext != '\n')
		{
			return std::string();
		}
	}

	const std::string::size_type uiOpenEnd = strXml.find('>', uiAfter);
	if(uiOpenEnd == std::string::npos)
	{
		return std::string();
	}

	std::string strClose = "</";
	strClose += szTag;
	strClose += ">";

	const std::string::size_type uiEnd = strXml.find(strClose, uiOpenEnd + 1);
	if(uiEnd == std::string::npos)
	{
		return std::string();
	}

	return strXml.substr(uiOpenEnd + 1, uiEnd - uiOpenEnd - 1);
}

std::string TrimWhitespace(const std::string& strText)
{
	const std::string::size_type uiStart = strText.find_first_not_of(" \t\r\n");
	if(uiStart == std::string::npos)
	{
		return std::string();
	}

	const std::string::size_type uiEnd = strText.find_last_not_of(" \t\r\n");
	return strText.substr(uiStart, uiEnd - uiStart + 1);
}

// Package GUIDs are written as {XXXXXXXX-....-XXXXXXXXXXXX}; compare without the braces.
std::string TrimBraces(const std::string& strText)
{
	std::string strResult = TrimWhitespace(strText);

	if(!strResult.empty() && strResult[0] == '{')
	{
		strResult.erase(0, 1);
	}
	if(!strResult.empty() && strResult[strResult.size() - 1] == '}')
	{
		strResult.erase(strResult.size() - 1);
	}

	return strResult;
}

// First XML file below strDir that defines game data, relative to strDir; empty if there is none.
std::wstring FindDatabaseXml(const std::wstring& strDir, const std::wstring& strRelative, int iDepth)
{
	if(iDepth > 8)
	{
		return std::wstring();
	}

	WIN32_FIND_DATAW kFindData;
	HANDLE hFind = FindFirstFileW((strDir + L"\\*").c_str(), &kFindData);
	if(hFind == INVALID_HANDLE_VALUE)
	{
		return std::wstring();
	}

	std::wstring strFound;

	do
	{
		if(wcscmp(kFindData.cFileName, L".") == 0 || wcscmp(kFindData.cFileName, L"..") == 0)
		{
			continue;
		}

		// A junction or symbolic link can point back up the tree, and the depth limit alone would
		// then rescan the same files; skip them.
		if((kFindData.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0)
		{
			continue;
		}

		const std::wstring strEntry = strDir + L"\\" + kFindData.cFileName;
		const std::wstring strEntryRelative = strRelative.empty() ? std::wstring(kFindData.cFileName) : strRelative + L"\\" + kFindData.cFileName;

		if((kFindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
		{
			strFound = FindDatabaseXml(strEntry, strEntryRelative, iDepth + 1);
		}
		else
		{
			const size_t cchName = wcslen(kFindData.cFileName);
			if(cchName > 4 && _wcsicmp(kFindData.cFileName + cchName - 4, L".xml") == 0)
			{
				// The root element is at the top of the file; a game data file can be tens of
				// megabytes, so only its head is read.
				const std::string strXml = ReadWholeFile(strEntry, 4 * 1024);
				if(strXml.find("<GameData") != std::string::npos)
				{
					strFound = strEntryRelative;
				}
			}
		}

		if(!strFound.empty())
		{
			break;
		}
	}
	while(FindNextFileW(hFind, &kFindData));

	FindClose(hFind);
	return strFound;
}

void FindContentPackages(const std::wstring& strDir, const std::string& strRelative, int iDepth, std::vector<CvContentPackage>& vPackages)
{
	if(iDepth > 8)
	{
		return;
	}

	WIN32_FIND_DATAW kFindData;
	HANDLE hFind = FindFirstFileW((strDir + L"\\*").c_str(), &kFindData);
	if(hFind == INVALID_HANDLE_VALUE)
	{
		return;
	}

	do
	{
		if(wcscmp(kFindData.cFileName, L".") == 0 || wcscmp(kFindData.cFileName, L"..") == 0)
		{
			continue;
		}

		const std::wstring strEntry = strDir + L"\\" + kFindData.cFileName;
		const std::string strEntryRelative = strRelative.empty() ? WideToUtf8(kFindData.cFileName) : strRelative + "\\" + WideToUtf8(kFindData.cFileName);

		if((kFindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0)
		{
			FindContentPackages(strEntry, strEntryRelative, iDepth + 1, vPackages);
		}
		else
		{
			const size_t cchName = wcslen(kFindData.cFileName);
			if(cchName <= 8 || _wcsicmp(kFindData.cFileName + cchName - 8, L".Civ5Pkg") != 0)
			{
				continue;
			}

			const std::string strXml = ReadWholeFile(strEntry, 64 * 1024);
			if(strXml.empty())
			{
				continue;
			}

			std::string strID = TrimBraces(GetElementText(strXml, "GUID"));
			if(strID.empty())
			{
				strID = TrimBraces(GetElementText(strXml, "PackageID"));
			}
			if(strID.empty())
			{
				strID = TrimBraces(GetElementText(strXml, "ID"));
			}

			// Firaxis packages are the reference data: they are what the game is supposed to read.
			// A package without a readable ID is not skipped: it is worth naming too.
			if(IsFiraxisPackageID(strID))
			{
				continue;
			}

			CvContentPackage kPackage;
			kPackage.strFile = strEntryRelative;

			// The name sits in a <Name><Value language="..."> block.
			const std::string strNameBlock = GetElementText(strXml, "Name");
			kPackage.strName = TrimWhitespace(GetElementText(strNameBlock, "Value"));
			if(kPackage.strName.empty())
			{
				kPackage.strName = TrimWhitespace(strNameBlock);
			}

			kPackage.strGameplayFile = WideToUtf8(FindDatabaseXml(strDir, std::wstring(), 0).c_str());

			vPackages.push_back(kPackage);
		}
	}
	while(FindNextFileW(hFind, &kFindData));

	FindClose(hFind);
}

// Every package below the game's Assets folder that Firaxis did not ship, scanned once per DLL load.
const std::vector<CvContentPackage>& GetContentPackages()
{
	static std::vector<CvContentPackage> s_vPackages;
	static bool s_bScanned = false;

	if(!s_bScanned)
	{
		wchar_t wszExePath[MAX_PATH];
		if(GetModuleFileNameW(NULL, wszExePath, _countof(wszExePath)) > 0)
		{
			std::wstring strAssets = wszExePath;
			const std::wstring::size_type uiSlash = strAssets.find_last_of(L'\\');
			if(uiSlash != std::wstring::npos)
			{
				strAssets = strAssets.substr(0, uiSlash) + L"\\Assets";
				FindContentPackages(strAssets, std::string(), 0, s_vPackages);
			}
		}

		// Set last: until the list is complete, another caller must not read it.
		s_bScanned = true;
	}

	return s_vPackages;
}

// One line per package that can stand in for the game's database, for the failure log.
std::string DescribeSuspiciousPackages()
{
	std::string strSummary;

	const std::vector<CvContentPackage>& vPackages = GetContentPackages();
	for(std::vector<CvContentPackage>::const_iterator it = vPackages.begin(); it != vPackages.end(); ++it)
	{
		strSummary += "\n  ";
		strSummary += it->strFile;
		if(!it->strName.empty())
		{
			strSummary += " (";
			strSummary += it->strName;
			strSummary += ")";
		}
		if(!it->strGameplayFile.empty())
		{
			strSummary += " replaces game database files with ";
			strSummary += it->strGameplayFile;
		}
	}
	return strSummary;
}
}
#endif
//------------------------------------------------------------------------------
Database::Results* CvDatabaseUtility::PrepareResults(const std::string& strKey, const char* szStmt)
{
	Database::Results* pResults = new Database::Results();

	if(DB.Execute(*pResults, szStmt))
	{
		Database::Results* pOldResults = GetResults(strKey);
		if(pOldResults)
			delete pOldResults;

		m_storedResults[strKey] = pResults;
		return pResults;
	}
	else
	{
		// Read the reason before discarding the result: its destructor goes through the database
		// layer, which may reset the connection's last error.
		const std::string strError = GetErrorMessage();

		delete pResults;

		// A failed prepare here means the gameplay database is missing tables or columns (corrupted
		// install, broken mod, or a package below Assets that sets up an older version of the tables).
		// Most callers dereference the NULL we return unchecked, so record why it failed before that
		// turns into an unexplained NULL dereference somewhere else.
		//
		// A broken database fails hundreds of queries in a row, so the package list is spelled out
		// once and merely referred to afterwards.
		static bool s_bPackagesLogged = false;

		if(s_bPackagesLogged)
		{
			CUSTOMLOG("Failed to prepare database query '%s': %s (see the first failure for the package list)\nQuery: %s",
				strKey.c_str(), strError.c_str(), szStmt);
		}
		else
		{
			s_bPackagesLogged = true;
#if defined(_WIN32)
			const std::string strPackages = DescribeSuspiciousPackages();
			CUSTOMLOG("Failed to prepare database query '%s': %s%s\nQuery: %s",
				strKey.c_str(), strError.c_str(),
				strPackages.empty() ? " (no package by another author below Assets)" : strPackages.c_str(),
				szStmt);
#else
			CUSTOMLOG("Failed to prepare database query '%s': %s\nQuery: %s", strKey.c_str(), strError.c_str(), szStmt);
#endif
		}
	}

	return NULL;
}
//------------------------------------------------------------------------------
bool CvDatabaseUtility::Initialize2DArray(int**& ppArray, const char* szTable1Name, const char* szTable2Name, int iDefault /* = 0 */)
{
	const int iCount1 = MaxRows(szTable1Name);
	const int iCount2 = MaxRows(szTable2Name);

	if(iCount1 <= 0 || iCount2 <= 0)
	{
		ppArray = NULL;
		CvAssertMsg(false, "Cannot initialize array to 0 size.");
		return false;
	}

	size_t iNumBytes = iCount1 * sizeof(int*) + iCount1 * iCount2 * sizeof(int);   // Custom (x64): sizeof(int*) is 8 bytes here
	unsigned char* pData = FNEW(unsigned char[iNumBytes], c_eCiv5GameplayDLL, 0);
	ppArray = (int**)pData;
	ppArray[0] = (int*)(pData + iCount1 * sizeof(int*));
	for(int i = 0; i < iCount2; ++i)
	{
		ppArray[0][i] = iDefault;
	}
	for(int i = 1; i < iCount1; i++)
	{
		ppArray[i] = ppArray[i-1] + iCount2;
		for(int j = 0; j < iCount2; ++j)
		{
			ppArray[i][j] = iDefault;
		}
	}

	return true;
}
//------------------------------------------------------------------------------
void CvDatabaseUtility::Initialize2DArray(int**& ppArray, const size_t iCount1, const size_t iCount2, int iDefault /*= 0*/)
{
	if(iCount1 <= 0 || iCount2 <= 0)
	{
		CvAssertMsg(false, "Cannot initialize array to 0 size.");
		return;
	}

	size_t iNumBytes = iCount1 * sizeof(int*) + iCount1 * iCount2 * sizeof(int);   // Custom (x64): sizeof(int*) is 8 bytes here
	unsigned char* pData = FNEW(unsigned char[iNumBytes], c_eCiv5GameplayDLL, 0);
	ppArray = (int**)pData;
	ppArray[0] = (int*)(pData + iCount1 * sizeof(int*));
	for(unsigned int i = 0; i < iCount2; ++i)
	{
		ppArray[0][i] = iDefault;
	}
	for(unsigned int i = 1; i < iCount1; i++)
	{
		ppArray[i] = ppArray[i-1] + iCount2;
		for(unsigned int j = 0; j < iCount2; ++j)
		{
			ppArray[i][j] = iDefault;
		}
	}
}
//------------------------------------------------------------------------------
void CvDatabaseUtility::SafeDelete2DArray(int**& ppArray)
{
	delete[] ppArray;
	ppArray = NULL;
}

//------------------------------------------------------------------------------
void CvDatabaseUtility::Initialize2DArray(Lazy2DArray& kArray, const char* szTable1Name, const char* szTable2Name)
{
	kArray.Init(MaxRows(szTable1Name), MaxRows(szTable2Name));
}
//------------------------------------------------------------------------------
void CvDatabaseUtility::Initialize2DArray(Lazy2DArray& kArray, size_t iCount1, size_t iCount2)
{
	kArray.Init(iCount1, iCount2);
}
//------------------------------------------------------------------------------
// The shared zero tables by shape. Held by pointer because CvGlobals::uninit, which frees them,
// also runs from the CvGlobals destructor during static destruction.
typedef std::map<std::pair<size_t, size_t>, int**> ZeroTableMap;
static ZeroTableMap* s_pZeroTables = NULL;
//------------------------------------------------------------------------------
Lazy2DArray::~Lazy2DArray()
{
	CvDatabaseUtility::SafeDelete2DArray(m_ppOwnArray);
}
//------------------------------------------------------------------------------
void Lazy2DArray::Init(size_t iCount1, size_t iCount2)
{
	if(s_pZeroTables == NULL)
		s_pZeroTables = new ZeroTableMap;

	int**& ppZeroTable = (*s_pZeroTables)[std::make_pair(iCount1, iCount2)];
	if(ppZeroTable == NULL)
		CvDatabaseUtility::Initialize2DArray(ppZeroTable, iCount1, iCount2);

	CvDatabaseUtility::SafeDelete2DArray(m_ppOwnArray);
	m_ppArray = ppZeroTable;
	m_iCount1 = iCount1;
	m_iCount2 = iCount2;
}
//------------------------------------------------------------------------------
void Lazy2DArray::Set(int i, int j, int iValue)
{
	if(m_ppOwnArray == NULL)
	{
		if(iValue == 0)
			return;
		CvDatabaseUtility::Initialize2DArray(m_ppOwnArray, m_iCount1, m_iCount2);
		m_ppArray = m_ppOwnArray;
	}
	m_ppOwnArray[i][j] = iValue;
}
//------------------------------------------------------------------------------
void Lazy2DArray::Add(int i, int j, int iValue)
{
	Set(i, j, m_ppArray[i][j] + iValue);
}
//------------------------------------------------------------------------------
void Lazy2DArray::FreeZeroTables()
{
	if(s_pZeroTables == NULL)
		return;

	for(ZeroTableMap::iterator it = s_pZeroTables->begin(); it != s_pZeroTables->end(); ++it)
		CvDatabaseUtility::SafeDelete2DArray(it->second);
	delete s_pZeroTables;
	s_pZeroTables = NULL;
}

//------------------------------------------------------------------------------
bool CvDatabaseUtility::PopulateArrayByExistence(bool*& pArray, const char* szTypeTableName, const char* szDataTableName, const char* szTypeColumn, const char* szFilterColumn, const char* szFilterValue)
{
	InitializeArray(pArray, MaxRows(szTypeTableName), false);

	std::string strKey = "_PABE_";
	strKey.append(szTypeTableName);
	strKey.append(szDataTableName);
	strKey.append(szFilterColumn);

	Database::Results* pResults = GetResults(strKey);
	if(pResults == NULL)
	{
		char szSQL[512];
		sprintf_s(szSQL, "select %s.ID from %s inner join %s on %s = %s.Type where %s = ?", szTypeTableName, szDataTableName, szTypeTableName, szTypeColumn, szTypeTableName, szFilterColumn);

		pResults = PrepareResults(strKey, szSQL);
		if(pResults == NULL)
			return false;
	}

	if(!pResults->Bind(1, szFilterValue, false))
	{
		CvAssertMsg(false, GetErrorMessage());
		return false;
	}

	while(pResults->Step())
	{
		const int idx = pResults->GetInt(0);
		pArray[idx] = true;
	}

	pResults->Reset();

	return true;
}
//------------------------------------------------------------------------------
bool CvDatabaseUtility::PopulateArrayByExistence(int*& pArray, const char* szTypeTableName, const char* szDataTableName, const char* szTypeColumn, const char* szFilterColumn, const char* szFilterValue)
{
	InitializeArray(pArray, MaxRows(szTypeTableName), -1);

	std::string strKey = "_PABE_";
	strKey.append(szTypeTableName);
	strKey.append(szDataTableName);
	strKey.append(szFilterColumn);

	Database::Results* pResults = GetResults(strKey);
	if(pResults == NULL)
	{
		char szSQL[512];
		sprintf_s(szSQL, "select %s.ID from %s inner join %s on %s = %s.Type where %s = ?", szTypeTableName, szDataTableName, szTypeTableName, szTypeColumn, szTypeTableName, szFilterColumn);
		pResults = PrepareResults(strKey, szSQL);
		if(pResults == NULL)
			return false;
	}

	if(!pResults->Bind(1, szFilterValue, false))
	{
		CvAssertMsg(false, GetErrorMessage());
		return false;
	}

	int idx = 0;
	while(pResults->Step())
	{
		pArray[idx++] = pResults->GetInt(0);
	}

	pResults->Reset();

	return true;
}
//------------------------------------------------------------------------------
bool CvDatabaseUtility::PopulateArrayByExistence(std::tr1::unordered_set<int>& set, const char* szTypeTableName, const char* szDataTableName, const char* szTypeColumn, const char* szFilterColumn, const char* szFilterValue)
{
	std::string strKey = "_PABE_";
	strKey.append(szTypeTableName);
	strKey.append(szDataTableName);
	strKey.append(szFilterColumn);

	Database::Results* pResults = GetResults(strKey);
	if(pResults == NULL)
	{
		char szSQL[512];
		sprintf_s(szSQL, "select %s.ID from %s inner join %s on %s = %s.Type where %s = ?", szTypeTableName, szDataTableName, szTypeTableName, szTypeColumn, szTypeTableName, szFilterColumn);
		pResults = PrepareResults(strKey, szSQL);
		if(pResults == NULL)
			return false;
	}

	if(!pResults->Bind(1, szFilterValue, false))
	{
		CvAssertMsg(false, GetErrorMessage());
		return false;
	}

	int idx = 0;
	while(pResults->Step())
	{
		set.insert(pResults->GetInt(0));
	}

	pResults->Reset();

	return true;
}
//------------------------------------------------------------------------------
bool CvDatabaseUtility::PopulateArrayByExistence(std::vector<int>& vector, const char* szTypeTableName, const char* szDataTableName, const char* szTypeColumn, const char* szFilterColumn, const char* szFilterValue)
{
	std::string strKey = "_PABE_";
	strKey.append(szTypeTableName);
	strKey.append(szDataTableName);
	strKey.append(szFilterColumn);

	Database::Results* pResults = GetResults(strKey);
	if(pResults == NULL)
	{
		char szSQL[512];
		sprintf_s(szSQL, "select %s.ID from %s inner join %s on %s = %s.Type where %s = ?", szTypeTableName, szDataTableName, szTypeTableName, szTypeColumn, szTypeTableName, szFilterColumn);
		pResults = PrepareResults(strKey, szSQL);
		if(pResults == NULL)
			return false;
	}

	if(!pResults->Bind(1, szFilterValue, false))
	{
		CvAssertMsg(false, GetErrorMessage());
		return false;
	}

	int idx = 0;
	while(pResults->Step())
	{
		vector.push_back(pResults->GetInt(0));
	}

	pResults->Reset();

	return true;
}
//------------------------------------------------------------------------------
bool CvDatabaseUtility::PopulateArrayByValue(int*& pArray, const char* szTypeTableName, const char* szDataTableName, const char* szTypeColumn, const char* szFilterColumn, const char* szFilterValue, const char* szValueColumn, int iDefaultValue /* = 0 */, int iMinArraySize /* = 0 */)
{
	int iSize = MaxRows(szTypeTableName);
	InitializeArray(pArray, (iSize<iMinArraySize)?iMinArraySize:iSize, iDefaultValue);

	std::string strKey = "_PABV_";
	strKey.append(szTypeTableName);
	strKey.append(szDataTableName);
	strKey.append(szFilterColumn);
	strKey.append(szValueColumn);

	Database::Results* pResults = GetResults(strKey);
	if(pResults == NULL)
	{
		char szSQL[512];
		sprintf_s(szSQL, "select %s.ID, %s from %s inner join %s on %s = %s.Type where %s = ?", szTypeTableName, szValueColumn, szDataTableName, szTypeTableName, szTypeColumn, szTypeTableName, szFilterColumn);
		pResults = PrepareResults(strKey, szSQL);
		if(pResults == NULL)
			return false;
	}

	if(!pResults->Bind(1, szFilterValue, false))
	{
		CvAssertMsg(false, GetErrorMessage());
		return false;
	}
	while(pResults->Step())
	{
		const int idx = pResults->GetInt(0);
		const int value = pResults->GetInt(1);
		pArray[idx] = value;
	}

	pResults->Reset();

	return true;
}
//------------------------------------------------------------------------------
bool CvDatabaseUtility::SetFlavors(int*& pFlavorsArray,
                                   const char* szTableName,
                                   const char* szFilterColumn,
                                   const char* szFilterValue,
                                   int iDefaultValue)
{
	return PopulateArrayByValue(pFlavorsArray, "Flavors", szTableName,
	                            "FlavorType", szFilterColumn, szFilterValue, "Flavor", iDefaultValue);
}
//------------------------------------------------------------------------------
bool CvDatabaseUtility::SetYields(int*& pYieldsArray,
                                  const char* szTableName,
                                  const char* szFilterColumn,
                                  const char* szFilterValue)
{
	return PopulateArrayByValue(pYieldsArray, "Yields", szTableName,
	                            "YieldType", szFilterColumn, szFilterValue, "Yield");
}
//------------------------------------------------------------------------------
int CvDatabaseUtility::MaxRows(const char* szTableName)
{
	char szSQL[256] = {0};
	sprintf_s(szSQL, "SELECT max(rowid) from %s", szTableName);
	Database::Results kResults;
	int maxValue = 0;
	if(DB.Execute(kResults, szSQL))
	{
		if(kResults.Step())
		{
			//Since some rowid's start at 0 in Civ, let's increase this # by 1.
			maxValue = kResults.GetInt(0) + 1;
		}
	}

	return maxValue;
}
//------------------------------------------------------------------------------
const char* CvDatabaseUtility::GetErrorMessage() const
{
	return DB.ErrorMessage();
}
//------------------------------------------------------------------------------