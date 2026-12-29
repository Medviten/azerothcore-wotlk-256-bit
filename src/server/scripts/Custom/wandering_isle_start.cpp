/*
 * Custom: F-134 Wandering Isle (Pandaren) start zone.
 *
 * With WanderingIsleStartZone.Enable on, a new Pandaren character (a race "The Lesson of the Sandy Fist", which
 * only Pandaren may take, allows), except a Death Knight, starts on the Wandering Isle (map 860), by Master Shang Xi
 * where Mists of Pandaria starts Pandaren, bound there, and given "Much to Learn" (MoP offers it with a spell this
 * port doesn't have). playercreateinfo stays as it is, so switching it off gives the races their normal start back.
 * The character row is saved before the create hook runs, so it gets the island's position written directly (as
 * F-137's ship start does): a teleport on the first login would cut into the intro flyby, whose camera the world
 * transfer stops while the client keeps flying it, with the UI up and Escape opening the menu.
 */

#include "DatabaseEnv.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PlayerScript.h"
#include "World.h"

enum WanderingIsleStart
{
    QUEST_MUCH_TO_LEARN             = 29404,
    QUEST_LESSON_OF_THE_SANDY_FIST  = 29406,  // Pandaren races only
    MAP_WANDERING_ISLE              = 860,
    ZONE_WANDERING_ISLE             = 5736,
};

static Position const WanderingIsleStartPos = { 1466.09f, 3465.98f, 181.86f, 2.87962f };

static bool StartsOnWanderingIsle(Player* player)
{
    if (!sWorld->getBoolConfig(CONFIG_WANDERING_ISLE_START_ZONE) || player->getClass() == CLASS_DEATH_KNIGHT)
        return false;

    Quest const* pandarenOnly = sObjectMgr->GetQuestTemplate(QUEST_LESSON_OF_THE_SANDY_FIST);
    return pandarenOnly && player->SatisfyQuestRace(pandarenOnly, false);
}

class WanderingIsleStartPlayerScript : public PlayerScript
{
public:
    WanderingIsleStartPlayerScript() : PlayerScript("WanderingIsleStartPlayerScript",
        { PLAYERHOOK_ON_CREATE, PLAYERHOOK_ON_FIRST_LOGIN }) { }

    void OnPlayerCreate(Player* player) override
    {
        if (!StartsOnWanderingIsle(player))
            return;

        CharacterDatabase.Execute("UPDATE characters SET map = {}, zone = {}, position_x = {}, position_y = {}, "
            "position_z = {}, orientation = {}, transguid = 0 WHERE guid = {}", uint32(MAP_WANDERING_ISLE),
            uint32(ZONE_WANDERING_ISLE), WanderingIsleStartPos.GetPositionX(), WanderingIsleStartPos.GetPositionY(),
            WanderingIsleStartPos.GetPositionZ(), WanderingIsleStartPos.GetOrientation(), player->GetGUID().GetCounter());
    }

    void OnPlayerFirstLogin(Player* player) override
    {
        if (!StartsOnWanderingIsle(player))
            return;

        WorldLocation start(MAP_WANDERING_ISLE, WanderingIsleStartPos);
        player->SetHomebind(start, ZONE_WANDERING_ISLE);

        // characters made before the create hook moved them, or switched on since
        if (player->GetMapId() != MAP_WANDERING_ISLE)
            player->TeleportTo(start);

        if (Quest const* first = sObjectMgr->GetQuestTemplate(QUEST_MUCH_TO_LEARN))
            if (player->CanAddQuest(first, false))
                player->AddQuestAndCheckCompletion(first, nullptr);
    }
};

void AddSC_wandering_isle_start()
{
    new WanderingIsleStartPlayerScript();
}
