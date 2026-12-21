// Copied from SSX 3 (the decomp's src/inline/wscriptcache_3ADC50.cpp).
// Out-of-line copies of the inlines in wscriptcache.h (see docs/decomp_workflow.md, "Inline copies"). In retail they
// follow inline/chunkresolve_3ADC18.
#include "common.h"
#include "world/wscriptcache.h"

namespace ssx::online::ssx3::game {

// The script at index in the script table, once the data is resolved (the PSP asserts on the header and the index).
const char* cWScriptCacheEntry::getWScriptScript(unsigned int index) const
{
    if (mState == 3) {
        return mpScriptHeader->WScriptScriptHeaders[index];
    }
    return 0;
}

int cWScriptCacheEntry::getNumGlobalScripts() const
{
    if (mState == 3 && mpScriptHeader != 0) {
        return mpScriptHeader->NumGlobalScriptData;
    }
    return 0;
}

// The global scripts, once the scripts are resolved (state 3).
const tWScriptGlobalData* cWScriptCacheEntry::getGlobalScripts() const
{
    if (mState == 3 && mpScriptHeader != 0) {
        return mpScriptHeader->GlobalScriptData;
    }
    return 0;
}

int cWScriptCacheEntry::getNumProcessScripts() const
{
    if (mState == 3 && mpScriptHeader != 0) {
        return mpScriptHeader->NumProcessScriptData;
    }
    return 0;
}

// The process scripts, once the scripts are resolved (state 3).
const tWScriptProcessData* cWScriptCacheEntry::getProcessScripts() const
{
    if (mState == 3 && mpScriptHeader != 0) {
        return mpScriptHeader->ProcessScriptData;
    }
    return 0;
}

int cWScriptCacheEntry::getNumMissionScripts() const
{
    if (mState == 3 && mpScriptHeader != 0) {
        return mpScriptHeader->NumMissionScriptData;
    }
    return 0;
}

// The mission scripts, once the scripts are resolved (state 3).
const tWScriptMissionData* cWScriptCacheEntry::getMissionScripts() const
{
    if (mState == 3 && mpScriptHeader != 0) {
        return mpScriptHeader->MissionScriptData;
    }
    return 0;
}

} // namespace ssx::online::ssx3::game
