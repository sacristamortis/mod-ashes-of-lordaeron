// 5.1.0: the client patch and the server's half of it are a module of their own now (mod-cornerstone). This file says so
// in the log when it is missing or too old. It looks for the table first: a query on a table that does not exist ends the server.
#include "DatabaseEnv.h"
#include "Log.h"
#include "ScriptMgr.h"
namespace
{
constexpr uint32 Needed = 10000;      // Cornerstone 1.0.0
class ashes_core_check final : public WorldScript
{
public:
    ashes_core_check() : WorldScript("ashes_core_check", { WORLDHOOK_ON_STARTUP }) { }
    void OnStartup() override
    {
        QueryResult there = WorldDatabase.Query("SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'campaign_core'");
        if (!there || !there->Fetch()[0].Get<uint64>())
        {
            LOG_ERROR("module", "The Ashes of Lordaeron needs mod-cornerstone, and it is not installed. Items, appearances, mounts and the Paladin's skills will be missing.");
            return;
        }
        QueryResult r = WorldDatabase.Query("SELECT version, number FROM campaign_core");
        if (!r || r->Fetch()[1].Get<uint32>() < Needed)
            LOG_ERROR("module", "The Ashes of Lordaeron needs mod-cornerstone 1.0.0 or newer. Installed: {}.", r ? r->Fetch()[0].Get<std::string>() : "none");
        else
            LOG_INFO("module", "The Ashes of Lordaeron 5.1.1, on Cornerstone {}", r->Fetch()[0].Get<std::string>());
    }
};
}
void AddSC_ashes_core_check() { new ashes_core_check(); }
