#include "CvGameCoreDLLPCH.h"
#include "CvLuaFormula.h"

bool CvLuaFormula::CacheResults(Database::Results& kResults, CvDatabaseUtility& kUtility)
{
	if (!CvBaseInfo::CacheResults(kResults, kUtility))
	{
		return false;
	}

	const char* text = kResults.GetText("Formula");
	if (text == nullptr)
	{
		m_strFormula = "";
	}
	else
	{
		m_strFormula = text;
	}

	return true;
}

std::string CvLuaFormula::GetFormula() const
{
	return m_strFormula;
}

std::vector<CvLuaFormula*>& CvLuaFormulaXMLEntries::GetEntries()
{
	return m_vEntries;
}
CvLuaFormula* CvLuaFormulaXMLEntries::GetEntry(LuaFormulaTypes eFormula)
{
	if (eFormula < 0 || eFormula >= m_vEntries.size())
	{
		return nullptr;
	}

	return m_vEntries[eFormula];
}
int CvLuaFormulaXMLEntries::GetNumEntries()
{
	return m_vEntries.size();
}

namespace lua {
	void PopulateEvaluatorGlobals(lua_State* l)
	{
		if (l == nullptr)
		{
			return;
		}
		lua_newtable(l); // GameInfo
		lua_newtable(l); // Units
		const int iNumUnits = GC.getNumUnitInfos();
		for (int i = 0; i < iNumUnits; ++i)
		{
			CvUnitEntry* pUnitInfo = GC.getUnitInfo((UnitTypes)i);
			if (!pUnitInfo)
			{
				continue;
			}
			lua_newtable(l);
			lua_pushstring(l, pUnitInfo->GetType());
			lua_setfield(l, -2, "Type");
			const ProjectTypes eProject = (ProjectTypes)pUnitInfo->GetProjectPrereq();
			const char* szProject = nullptr;
			if (eProject != NO_PROJECT)
			{
				CvProjectEntry* pProjectInfo = GC.getProjectInfo(eProject);
				if (pProjectInfo)
				{
					szProject = pProjectInfo->GetType();
				}
			}
			if (szProject)
			{
				lua_pushstring(l, szProject);
			}
			else
			{
				lua_pushnil(l);
			}
			lua_setfield(l, -2, "ProjectPrereq");
			lua_pushinteger(l, i);
			lua_pushvalue(l, -2);
			lua_settable(l, -4);
			lua_pop(l, 1);
		}
		lua_setfield(l, -2, "Units");
		lua_setglobal(l, "GameInfo");
	}

	Evaluator* EvaluatorManager::GetEvaluator(const char* type)
	{
		if (m_pGlobal == nullptr)
		{
			return nullptr;
		}
		LuaFormulaTypes eType = static_cast<LuaFormulaTypes>(m_pGlobal->getInfoTypeForString(type));
		return GetEvaluator(eType);
	}

	Evaluator* EvaluatorManager::GetEvaluator(LuaFormulaTypes eType)
	{
		auto it = m_data.find(eType);
		if (it == m_data.end())
		{
			return nullptr;
		}

		return it->second;
	}

	bool EvaluatorManager::Init(CvGlobals* gc)
	{
		if (gc == nullptr)
		{
			return false;
		}

		m_pGlobal = gc;
		for (auto& pair : m_data) delete pair.second;
		m_data.clear();

		EvaluatorFactory factory;
		for (auto* formula : gc->GetLuaFormulaEntries())
		{
			Evaluator* evaluator = new Evaluator();
			if (!factory.Init(formula, evaluator))
			{
				delete evaluator;
				continue;
			}
			m_data[static_cast<LuaFormulaTypes>(formula->GetID())] = evaluator;
		}

		return true;
	}
}
