// 5.1.1: the experience of the campaign's quests.
// mod-individual-progression gives quests their original experience instead of the higher values of 3.3.5. It takes them from its
// table custom_quest_xp, reads it once at the start, and makes the table anew whenever its own SQL file runs again. So the
// campaign's values can't be left to SQL: they are looked over at every start and put back where they are missing.
// This has to happen before that module reads the table. Both do it in the same hook, and the core calls the modules in the order
// of their names, so this one comes first. If that ever changes, the values count from the next start on.
#include "ashes_quest_xp_data.h"
#include "DatabaseEnv.h"
#include "Log.h"
#include "ScriptMgr.h"
#include <unordered_map>
namespace
{
class ashes_quest_xp final : public WorldScript
{
public:
    ashes_quest_xp() : WorldScript("ashes_quest_xp", { WORLDHOOK_ON_BEFORE_CONFIG_LOAD }) { }
    void OnBeforeConfigLoad(bool reload) override
    {
        if (reload)
            return;
        // Looked up first: a query on a table that does not exist ends the server.
        QueryResult there = WorldDatabase.Query("SELECT COUNT(*) FROM information_schema.TABLES WHERE TABLE_SCHEMA = DATABASE() AND TABLE_NAME = 'custom_quest_xp'");
        if (!there || !there->Fetch()[0].Get<uint64>())
            return;
        std::unordered_map<uint32, uint32> have;
        if (QueryResult r = WorldDatabase.Query("SELECT entry, xpValue FROM custom_quest_xp"))
            do
                have[r->Fetch()[0].Get<uint32>()] = r->Fetch()[1].Get<uint32>();
            while (r->NextRow());
        std::string rows;
        uint32 count = 0;
        for (AshesQuestXp::Value const& v : AshesQuestXp::Values)
            if (auto it = have.find(v.quest); it == have.end() || it->second != v.xp)
            {
                rows += Acore::StringFormat("{}({},{})", count ? "," : "", v.quest, v.xp);
                ++count;
            }
        if (!count)
            return;
        WorldDatabase.DirectExecute("REPLACE INTO custom_quest_xp (entry, xpValue) VALUES " + rows);
        LOG_INFO("module", "The Ashes of Lordaeron: experience of {} quests put back into custom_quest_xp.", count);
    }
};
}
void AddSC_ashes_quest_xp() { new ashes_quest_xp(); }
