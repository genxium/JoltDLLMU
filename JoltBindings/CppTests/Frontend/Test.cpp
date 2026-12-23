#include "TestHelper.h"
#include "DebugLog.h"

#include "FrontendBattle.h"
#include "NpcReactionConsts.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <filesystem>

#include <google/protobuf/repeated_field.h>

using namespace jtshared;
using namespace std::filesystem;

const int pbBufferSizeLimit = (1 << 14);
char pbByteBuffer[pbBufferSizeLimit];
char rdfFetchBuffer[pbBufferSizeLimit];
char stepResultFetchBuffer[pbBufferSizeLimit];
char upsyncSnapshotBuffer[pbBufferSizeLimit];
const char* const selfPlayerId = "foobar";
int selfCmdAuthKey = 123456;
path executableFolder;

void reloadNativeConfigBaseline();

RenderFrame* mockStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.bladegirl();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(+90);
    playerCh2->set_y(300);
    playerCh2->set_speed(cc2.speed());
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(cc2.hp());
    playerCh2->set_species_id(playerCh2Species);
    playerCh2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

/*
[GOLEM] The first multipart species: 1 player + 1 Golem on a flat floor. The Golem is spawned above the floor
in "InAirIdle1NoJump" and must fall onto it, i.e. this test is the harness for the compound-shape work.
*/
RenderFrame* mockGolemTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(+75); // INSIDE the Golem's "TERRAIN_ONLY" right leg (world x 34..100 after it settles at x=20), but clear of the torso/shield/fist
    playerCh1->set_y(150);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NIdle);
    auto npcCh1 = npc1->mutable_chd();
    auto golemSpecies = chSpecies.golem();
    auto golemCc = characterConfigs[golemSpecies];
    npcCh1->set_x(+20);
    npcCh1->set_y(300);
    npcCh1->set_speed(golemCc.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(0);
    npcCh1->set_q_y(0);
    npcCh1->set_q_z(0);
    npcCh1->set_q_w(1);
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(golemCc.hp());
    npcCh1->set_species_id(golemSpecies);
    // [WARNING] Same team as the player ON PURPOSE: the Golem now has "HasVisionReaction", so a hostile team id
    // would make it hunt and walk out of the leg geometry that this case is asserting (see "runTestCase52" for
    // the hunting counterpart).
    npcCh1->set_bullet_team_id(1);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockBlacksaber1VisionTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NIdle);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.blacksaber1_test_with_vision();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(+80);
    npcCh1->set_y(100);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(cTurnbackAroundYAxis.GetX());
    npcCh1->set_q_y(cTurnbackAroundYAxis.GetY());
    npcCh1->set_q_z(cTurnbackAroundYAxis.GetZ());
    npcCh1->set_q_w(cTurnbackAroundYAxis.GetW());
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(3);

    auto npc2 = startRdf->mutable_npcs(1);
    npc2->set_id(npcIdCounter++);
    npc2->set_goal_as_npc(NpcGoal::NPatrol);
    auto npcCh2 = npc2->mutable_chd();
    auto npcCh2Species = chSpecies.blacksaber1_test_with_vision();
    auto npcCc2 = characterConfigs[npcCh2Species];
    npcCh2->set_x(+350);
    npcCh2->set_y(580);
    npcCh2->set_speed(npcCc2.speed());
    npcCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh2->set_frames_to_recover(0);
    npcCh2->set_q_x(0);
    npcCh2->set_q_y(0);
    npcCh2->set_q_z(0);
    npcCh2->set_q_w(1);
    npcCh2->set_aiming_q_x(0);
    npcCh2->set_aiming_q_y(0);
    npcCh2->set_aiming_q_z(0);
    npcCh2->set_aiming_q_w(1);
    npcCh2->set_vel_x(0);
    npcCh2->set_vel_y(0);
    npcCh2->set_hp(10); // For easier death
    npcCh2->set_species_id(npcCh2Species);
    npcCh2->set_bullet_team_id(3);
    
    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockSliderTrapTestStartRdf1(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;
    uint32_t dynamicTrapCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.bladegirl();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(+90);
    playerCh2->set_y(300);
    playerCh2->set_speed(cc2.speed());
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(cc2.hp());
    playerCh2->set_species_id(playerCh2Species);
    playerCh2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    auto dynamicTrap1 = startRdf->mutable_dynamic_traps(0);
    dynamicTrap1->set_id(42);
    dynamicTrap1->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    ++dynamicTrapCount;
    
    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_dynamic_trap_count(dynamicTrapCount);

    return startRdf;
}

RenderFrame* mockSliderTrapTestStartRdf2(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;
    uint32_t dynamicTrapCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.bladegirl();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(+90);
    playerCh2->set_y(300);
    playerCh2->set_speed(cc2.speed());
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(cc2.hp());
    playerCh2->set_species_id(playerCh2Species);
    playerCh2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    auto dynamicTrap1 = startRdf->mutable_dynamic_traps(0);
    dynamicTrap1->set_id(42);
    dynamicTrap1->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    ++dynamicTrapCount;

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_dynamic_trap_count(dynamicTrapCount);

    return startRdf;
}

RenderFrame* mockSliderTrapTestStartRdf3(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;
    uint32_t dynamicTrapCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-50);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.bladegirl();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(+100);
    playerCh2->set_y(200);
    playerCh2->set_speed(cc2.speed());
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(cc2.hp());
    playerCh2->set_species_id(playerCh2Species);
    playerCh2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    auto dynamicTrap1 = startRdf->mutable_dynamic_traps(0);
    dynamicTrap1->set_id(42);
    dynamicTrap1->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    ++dynamicTrapCount;

    auto dynamicTrap2 = startRdf->mutable_dynamic_traps(1);
    dynamicTrap2->set_id(43);
    dynamicTrap2->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    ++dynamicTrapCount;

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_dynamic_trap_count(dynamicTrapCount);

    return startRdf;
}

RenderFrame* mockRollbackChasingAlignTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.bladegirl();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(+90);
    playerCh2->set_y(300);
    playerCh2->set_speed(cc2.speed());
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(cc2.hp());
    playerCh2->set_species_id(playerCh2Species);
    playerCh2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.bladegirl();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(+70);
    npcCh1->set_y(200);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(cTurnbackAroundYAxis.GetX());
    npcCh1->set_q_y(cTurnbackAroundYAxis.GetY());
    npcCh1->set_q_z(cTurnbackAroundYAxis.GetZ());
    npcCh1->set_q_w(cTurnbackAroundYAxis.GetW());
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(3);
    
    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockRollbackChasingAlignTestStartRdf2(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.bladegirl();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(+90);
    playerCh2->set_y(300);
    playerCh2->set_speed(cc2.speed());
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(cc2.hp());
    playerCh2->set_species_id(playerCh2Species);
    playerCh2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.bladegirl();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(+0);
    npcCh1->set_y(200);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(cTurnbackAroundYAxis.GetX());
    npcCh1->set_q_y(cTurnbackAroundYAxis.GetY());
    npcCh1->set_q_z(cTurnbackAroundYAxis.GetZ());
    npcCh1->set_q_w(cTurnbackAroundYAxis.GetW());
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(3);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_pickable_id_counter(pickableIdCounter);

    int dynamicTrapCount = 0;
    auto dynamicTrap1 = startRdf->mutable_dynamic_traps(0);
    dynamicTrap1->set_id(42);
    dynamicTrap1->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    ++dynamicTrapCount;

    auto dynamicTrap2 = startRdf->mutable_dynamic_traps(1);
    dynamicTrap2->set_id(43);
    dynamicTrap2->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    ++dynamicTrapCount;

    startRdf->set_dynamic_trap_count(dynamicTrapCount);

    return startRdf;
}

RenderFrame* mockFallenDeathRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.bladegirl();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(+80);
    playerCh2->set_y(200);
    playerCh2->set_speed(cc2.speed());
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(cc2.hp());
    playerCh2->set_species_id(playerCh2Species);
    playerCh2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockBladeGirlSkillRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bladegirl();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.bountyhunter();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(+90);
    playerCh2->set_y(200);
    playerCh2->set_speed(cc2.speed());
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(cc2.hp());
    playerCh2->set_species_id(playerCh2Species);
    playerCh2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.bladegirl();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(+5);
    npcCh1->set_y(200);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(cTurnbackAroundYAxis.GetX());
    npcCh1->set_q_y(cTurnbackAroundYAxis.GetY());
    npcCh1->set_q_z(cTurnbackAroundYAxis.GetZ());
    npcCh1->set_q_w(cTurnbackAroundYAxis.GetW());
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(3);
    
    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockBountyHunterSkillRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.bladegirl();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(+90);
    playerCh2->set_y(200);
    playerCh2->set_speed(cc2.speed());
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(cc2.hp());
    playerCh2->set_species_id(playerCh2Species);
    playerCh2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.bladegirl();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(+100);
    npcCh1->set_y(200);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(cTurnbackAroundYAxis.GetX());
    npcCh1->set_q_y(cTurnbackAroundYAxis.GetY());
    npcCh1->set_q_z(cTurnbackAroundYAxis.GetZ());
    npcCh1->set_q_w(cTurnbackAroundYAxis.GetW());
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(3);
    
    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockVictoryRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    int triggerCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    uint32_t victoryTriggerId = 42;

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_publishing_to_trigger_id_upon_exhausted(victoryTriggerId);    
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.bladegirl();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(+5);
    npcCh1->set_y(200);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(cTurnbackAroundYAxis.GetX());
    npcCh1->set_q_y(cTurnbackAroundYAxis.GetY());
    npcCh1->set_q_z(cTurnbackAroundYAxis.GetZ());
    npcCh1->set_q_w(cTurnbackAroundYAxis.GetW());
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(10); // For easier death
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(3);

    auto npc2 = startRdf->mutable_npcs(1);
    npc2->set_id(npcIdCounter++);
    npc2->set_publishing_to_trigger_id_upon_exhausted(victoryTriggerId);    
    auto npcCh2 = npc2->mutable_chd();
    auto npcCh2Species = chSpecies.bladegirl();
    auto npcCc2 = characterConfigs[npcCh2Species];
    npcCh2->set_x(+80);
    npcCh2->set_y(200);
    npcCh2->set_speed(npcCc2.speed());
    npcCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh2->set_frames_to_recover(0);
    npcCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    npcCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    npcCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    npcCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    npcCh2->set_aiming_q_x(0);
    npcCh2->set_aiming_q_y(0);
    npcCh2->set_aiming_q_z(0);
    npcCh2->set_aiming_q_w(1);
    npcCh2->set_vel_x(0);
    npcCh2->set_vel_y(0);
    npcCh2->set_hp(10); // For easier death
    npcCh2->set_species_id(npcCh2Species);
    npcCh2->set_bullet_team_id(3);

    auto tr1 = startRdf->mutable_triggers(0);
    tr1->set_id(victoryTriggerId);
    tr1->set_trt(globalPrimitiveConsts->trts().victory());
    ++triggerCount;
    
    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_trigger_count(triggerCount);

    return startRdf;
}

RenderFrame* mockSlipJumpStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-60);
    playerCh1->set_y(116);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockNpcSpawnerRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    int triggerCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    uint32_t movementTriggerId = 42;

    auto tr1 = startRdf->mutable_triggers(0);
    tr1->set_id(movementTriggerId);
    tr1->set_trt(globalPrimitiveConsts->trts().by_movement());
    tr1->set_x(+0);
    tr1->set_y(116);
    ++triggerCount;

    uint32_t npcSpawnerTriggerId = 43;

    auto tr2 = startRdf->mutable_triggers(1);
    tr2->set_id(npcSpawnerTriggerId);
    tr2->set_trt(globalPrimitiveConsts->trts().indi_wave_npc_spawner());
    tr2->set_x(+90);
    tr2->set_y(116);
    tr2->set_z(0);
    tr2->set_state(TriggerState::TrReady);
    ++triggerCount;

    uint32_t victoryTriggerId = 44;
    auto tr3 = startRdf->mutable_triggers(2);
    tr3->set_id(victoryTriggerId);
    tr3->set_trt(globalPrimitiveConsts->trts().victory());
    ++triggerCount;
    
    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_trigger_count(triggerCount);

    return startRdf;
}

RenderFrame* mockRollbackChargePredictionRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bladegirl();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.bountyhunter();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(+90);
    playerCh2->set_y(200);
    playerCh2->set_speed(cc2.speed());
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(cc2.hp());
    playerCh2->set_species_id(playerCh2Species);
    playerCh2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockAimingRayTestRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    int triggerCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    uint32_t movementTriggerId = 42;

    auto tr1 = startRdf->mutable_triggers(0);
    tr1->set_id(movementTriggerId);
    tr1->set_trt(globalPrimitiveConsts->trts().by_movement());
    tr1->set_x(+0);
    tr1->set_y(116);
    ++triggerCount;

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_trigger_count(triggerCount);

    return startRdf;
}

RenderFrame* mockBulletCollisionTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-200);
    playerCh1->set_y(105);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.bountyhunter();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(+200);
    playerCh2->set_y(105);
    playerCh2->set_speed(cc2.speed());
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(cc2.hp());
    playerCh2->set_species_id(playerCh2Species);
    playerCh2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockPistolMagazineTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-16);
    playerCh1->set_y(105);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.blacksaber1();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(+16);
    playerCh2->set_y(105);
    playerCh2->set_speed(cc2.speed());
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(cc2.hp());
    playerCh2->set_species_id(playerCh2Species);
    playerCh2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockConveyorBeltTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;
    uint32_t dynamicTrapCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(0);
    playerCh1->set_y(640);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto dynamicTrap1 = startRdf->mutable_dynamic_traps(0);
    dynamicTrap1->set_id(42);
    dynamicTrap1->set_tpt(globalPrimitiveConsts->tpts().conveyor_belt());
    ++dynamicTrapCount;

    auto dynamicTrap2 = startRdf->mutable_dynamic_traps(1);
    dynamicTrap2->set_id(43);
    dynamicTrap2->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    ++dynamicTrapCount;

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_dynamic_trap_count(dynamicTrapCount);

    return startRdf;
}

RenderFrame* mockCrouchTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;
    uint32_t dynamicTrapCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(784);
    playerCh1->set_y(160);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NPatrol);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.blacksaber1_test_with_vision();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(+900);
    npcCh1->set_y(320);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(0);
    npcCh1->set_q_y(1);
    npcCh1->set_q_z(0);
    npcCh1->set_q_w(0);
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(3);

    auto dynamicTrap1 = startRdf->mutable_dynamic_traps(0);
    dynamicTrap1->set_id(42);
    dynamicTrap1->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    ++dynamicTrapCount;

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_dynamic_trap_count(dynamicTrapCount);

    return startRdf;
}

RenderFrame* mockBulletHitReactionTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    playerCh1->set_btn_b_holding_rdf_cnt(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NIdleIfGoHuntingThenPatrol);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.blacksaber1();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(+80);
    npcCh1->set_y(100);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(0);
    npcCh1->set_q_y(0);
    npcCh1->set_q_z(0);
    npcCh1->set_q_w(1);
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(100);
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(3);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockBlackShooterTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(320);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NPatrol);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.blackshooter1();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(430);
    npcCh1->set_y(100);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(0);
    npcCh1->set_q_y(1);
    npcCh1->set_q_z(0);
    npcCh1->set_q_w(0);
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(3);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockBlackThrowerTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.blackthrower1_test_with_vision();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-120);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NIdleIfGoHuntingThenPatrol);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.blackthrower1_test_with_vision();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(+80);
    npcCh1->set_y(100);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(0);
    npcCh1->set_q_y(1);
    npcCh1->set_q_z(0);
    npcCh1->set_q_w(0);
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(2);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockDeadBulletLeftShiftTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(754);
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.blackthrower1_test_with_vision();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-120);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NIdleIfGoHuntingThenPatrol);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.blacksaber1();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(+80);
    npcCh1->set_y(100);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(0);
    npcCh1->set_q_y(1);
    npcCh1->set_q_z(0);
    npcCh1->set_q_w(0);
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(1);

    auto bl1 = startRdf->mutable_bullets(0);
    bl1->set_id(bulletIdCounter++);
    bl1->set_skill_id(1024);
    bl1->set_active_skill_hit(1);
    bl1->set_bl_state(BulletState::Vanishing);
    bl1->set_frames_in_bl_state(24);
    bl1->set_x(0);
    bl1->set_y(120);
    bl1->set_offender_ud(UDT_NPC + npc1->id());
    bl1->set_originated_render_frame_id(startRdf->id() - 55);

    auto bl2 = startRdf->mutable_bullets(1);
    bl2->set_id(bulletIdCounter++);
    bl2->set_skill_id(1027);
    bl2->set_active_skill_hit(1);
    bl2->set_bl_state(BulletState::StartUp);
    bl2->set_frames_in_bl_state(46);
    bl2->set_x(-50);
    bl2->set_y(120);
    bl2->set_offender_ud(UDT_PLAYER + player1->join_index());
    bl2->set_originated_render_frame_id(startRdf->id() - 46);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_bullet_count(bulletIdCounter - 1);

    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockNpcSpawnerRdf2(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    int triggerCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    uint32_t movementTriggerId = 42;

    auto tr1 = startRdf->mutable_triggers(0);
    tr1->set_id(movementTriggerId);
    tr1->set_trt(globalPrimitiveConsts->trts().by_movement());
    tr1->set_x(+0);
    tr1->set_y(116);
    ++triggerCount;

    uint32_t npcSpawnerTriggerId = 43;

    auto tr2 = startRdf->mutable_triggers(1);
    tr2->set_id(npcSpawnerTriggerId);
    tr2->set_trt(globalPrimitiveConsts->trts().indi_wave_npc_spawner());
    tr2->set_x(+90);
    tr2->set_y(116);
    tr2->set_z(0);
    tr2->set_state(TriggerState::TrReady);
    ++triggerCount;

    uint32_t victoryTriggerId = 44;
    auto tr3 = startRdf->mutable_triggers(2);
    tr3->set_id(victoryTriggerId);
    tr3->set_trt(globalPrimitiveConsts->trts().victory());
    ++triggerCount;
    
    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_trigger_count(triggerCount);

    return startRdf;
}

RenderFrame* mockRigidSpinForceCrouchingTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;
    uint32_t dynamicTrapCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(32);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto dynamicTrap1 = startRdf->mutable_dynamic_traps(0);
    dynamicTrap1->set_id(42);
    dynamicTrap1->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    ++dynamicTrapCount;

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_dynamic_trap_count(dynamicTrapCount);

    return startRdf;
}

RenderFrame* mockRigidSpinForceCrouchingTestStartRdf2(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;
    uint32_t dynamicTrapCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-64);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto dynamicTrap1 = startRdf->mutable_dynamic_traps(0);
    dynamicTrap1->set_id(42);
    dynamicTrap1->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    ++dynamicTrapCount;

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_dynamic_trap_count(dynamicTrapCount);

    return startRdf;
}

RenderFrame* mockBtnFTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    int pickableCount = 0;
    int triggerCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NIdleIfGoHuntingThenPatrol);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.blacksaber1_test_with_vision();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(+200);
    npcCh1->set_y(200);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(0);
    npcCh1->set_q_y(1);
    npcCh1->set_q_z(0);
    npcCh1->set_q_w(0);
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(3);

    uint32_t btnFTriggerId = 42;

    auto tr1 = startRdf->mutable_triggers(0);
    tr1->set_id(btnFTriggerId);
    tr1->set_trt(globalPrimitiveConsts->trts().by_pattern_f());
    tr1->set_x(+20);
    tr1->set_y(116);
    tr1->set_z(0);
    tr1->set_state(TriggerState::TrReady);
    ++triggerCount;
    
    uint32_t pickupSpawnerTrigger1Id = 43;

    auto tr2 = startRdf->mutable_triggers(1);
    tr2->set_id(pickupSpawnerTrigger1Id);
    tr2->set_trt(globalPrimitiveConsts->trts().indi_wave_pickable_spawner());
    tr2->set_x(tr1->x());
    tr2->set_y(tr1->y());
    tr2->set_z(tr1->z());
    tr2->set_state(TriggerState::TrReady);
    ++triggerCount;

    uint32_t pickupSpawnerTrigger2Id = 44;

    auto tr3 = startRdf->mutable_triggers(2);
    tr3->set_id(pickupSpawnerTrigger2Id);
    tr3->set_trt(globalPrimitiveConsts->trts().indi_wave_pickable_spawner());
    tr3->set_x(+200);
    tr3->set_y(116);
    tr3->set_z(0);
    tr3->set_state(TriggerState::TrReady);
    ++triggerCount;

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);
    startRdf->set_pickable_count(pickableIdCounter-1);

    startRdf->set_trigger_count(triggerCount);

    return startRdf;
}

RenderFrame* mockTriggerTrapInteractionTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;
    uint32_t dynamicTrapCount = 0;
    int triggerCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(0);
    playerCh1->set_y(640);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto tr1 = startRdf->mutable_triggers(0);
    tr1->set_id(101);
    tr1->set_trt(globalPrimitiveConsts->trts().by_attack());
    tr1->set_x(+100);
    tr1->set_y(+116);
    tr1->set_z(0);
    tr1->set_state(TriggerState::TrReady);
    ++triggerCount;

    auto dynamicTrap1 = startRdf->mutable_dynamic_traps(0);
    dynamicTrap1->set_id(42);
    dynamicTrap1->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    ++dynamicTrapCount;

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_trigger_count(triggerCount);
    startRdf->set_dynamic_trap_count(dynamicTrapCount);

    return startRdf;
}

RenderFrame* mockDef1Rdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.shieldguard1();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.bountyhunter();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(+80);
    playerCh2->set_y(200);
    playerCh2->set_speed(cc2.speed());
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(cc2.hp());
    playerCh2->set_species_id(playerCh2Species);
    playerCh2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockBat1TestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bladegirl();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-100);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NPatrol);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.bat1_test_with_vision();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(450);
    npcCh1->set_y(240);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::Walking);
    npcCh1->set_frames_to_recover(0);
    // Intentionally NOT facing player at the beginning to test turnaround logic
    npcCh1->set_q_x(0);
    npcCh1->set_q_y(0);
    npcCh1->set_q_z(0);
    npcCh1->set_q_w(1); 
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(npcCc1.speed());
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(3);


    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockStairsStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-130);
    playerCh1->set_y(116);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockRegularSlopeStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(+450);
    playerCh1->set_y(116);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(1);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(0);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockBossRoomStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;
    uint32_t dynamicTrapCount = 0;
    
    int triggerCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-150);
    playerCh1->set_y(105);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(1);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(0);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    uint32_t frontTriggerId = 1;
    uint32_t backTriggerId = 2;
    uint32_t flipflopTriggerId = 3;
    uint32_t bossDeadTriggerId = 4;
    uint32_t bossAwakingTriggerId = 5;

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NPatrol);
    npc1->set_subscribes_to_trigger_id(bossAwakingTriggerId);
    npc1->set_publishing_to_trigger_id_upon_exhausted(bossDeadTriggerId);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.wolverine1_test_with_vision();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(200);
    npcCh1->set_y(105);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::Dimmed);
    npcCh1->set_frames_to_recover(0);
    // Intentionally NOT facing player at the beginning to test turnaround logic
    npcCh1->set_q_x(0);
    npcCh1->set_q_y(1);
    npcCh1->set_q_z(0);
    npcCh1->set_q_w(0); 
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(1); // Touch to die
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(3);

    float floorOffsetY = 100.f;

    auto dynamicTrap1 = startRdf->mutable_dynamic_traps(0);
    dynamicTrap1->set_id(42);
    dynamicTrap1->set_tpt(globalPrimitiveConsts->tpts().boss_door());
    dynamicTrap1->set_x(0);
    dynamicTrap1->set_y(32.f + floorOffsetY);
    dynamicTrap1->set_trap_state(TrapState::TpIdle);
    ++dynamicTrapCount;

    auto dynamicTrap2 = startRdf->mutable_dynamic_traps(1);
    dynamicTrap2->set_id(43);
    dynamicTrap2->set_tpt(globalPrimitiveConsts->tpts().boss_door());
    dynamicTrap2->set_x(256);
    dynamicTrap2->set_y(32.f + floorOffsetY);
    dynamicTrap2->set_trap_state(TrapState::TpIdle);
    ++dynamicTrapCount;

    auto tr1 = startRdf->mutable_triggers(0); // Front door open-trigger
    tr1->set_id(frontTriggerId);
    tr1->set_trt(globalPrimitiveConsts->trts().by_movement());
    tr1->set_x(-20);
    tr1->set_y(+32 + floorOffsetY);
    tr1->set_z(0);
    tr1->set_state(TriggerState::TrReady);
    ++triggerCount;

    auto tr2 = startRdf->mutable_triggers(1); // Front door close-trigger
    tr2->set_id(backTriggerId);
    tr2->set_trt(globalPrimitiveConsts->trts().by_movement());
    tr2->set_x(+40);
    tr2->set_y(+32 + floorOffsetY);
    tr2->set_z(0);
    tr2->set_state(TriggerState::TrReady);
    ++triggerCount;

    auto tr3 = startRdf->mutable_triggers(2); // Front door flipflop trigger
    tr3->set_id(flipflopTriggerId);
    tr3->set_trt(globalPrimitiveConsts->trts().flip_flop());
    tr3->set_x(0);
    tr3->set_y(+32 + floorOffsetY);
    tr3->set_z(0);
    tr3->set_state(TriggerState::TrReady);
    ++triggerCount;

    auto tr4 = startRdf->mutable_triggers(3); // Back door trigger
    tr4->set_id(bossDeadTriggerId);
    tr4->set_trt(globalPrimitiveConsts->trts().save_point());
    tr4->set_x(360);
    tr4->set_y(+32 + floorOffsetY);
    tr4->set_z(0);
    tr4->set_state(TriggerState::TrReady);
    ++triggerCount;

    auto tr5 = startRdf->mutable_triggers(4); // Boss awakening trigger
    tr5->set_id(bossAwakingTriggerId);
    tr5->set_trt(globalPrimitiveConsts->trts().by_movement());
    tr5->set_x(30);
    tr5->set_y(+256 + floorOffsetY);
    tr5->set_z(0);
    tr5->set_state(TriggerState::TrReady);
    ++triggerCount;

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_trigger_count(triggerCount);
    startRdf->set_dynamic_trap_count(dynamicTrapCount);

    return startRdf;
}

RenderFrame* mockBladeGirlSkillRdf2(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bladegirl();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.bladegirl();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(+5);
    npcCh1->set_y(200);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(cTurnbackAroundYAxis.GetX());
    npcCh1->set_q_y(cTurnbackAroundYAxis.GetY());
    npcCh1->set_q_z(cTurnbackAroundYAxis.GetZ());
    npcCh1->set_q_w(cTurnbackAroundYAxis.GetW());
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(3);
    
    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockSpringTrapTestStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;
    uint32_t dynamicTrapCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bladegirl();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(0);
    playerCh1->set_y(300);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto spring = startRdf->mutable_dynamic_traps(0);
    spring->set_id(42);
    spring->set_tpt(globalPrimitiveConsts->tpts().spring());
    spring->set_x(0);
    spring->set_y(+116);
    ++dynamicTrapCount;

    auto brick1 = startRdf->mutable_dynamic_traps(1);
    brick1->set_id(1);
    brick1->set_tpt(globalPrimitiveConsts->tpts().brick());
    brick1->set_x(100);
    brick1->set_y(+116);
    ++dynamicTrapCount;
    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_dynamic_trap_count(dynamicTrapCount);

    return startRdf;
}

RenderFrame* mockTerrainSpikeStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;
    uint32_t dynamicTrapCount = 0;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-60);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto dynamicTrap1 = startRdf->mutable_dynamic_traps(0);
    dynamicTrap1->set_id(42);
    dynamicTrap1->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    ++dynamicTrapCount;

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    startRdf->set_dynamic_trap_count(dynamicTrapCount);

    return startRdf;
}

RenderFrame* mockRefRdf(int refRdfId, google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto refRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    refRdf->set_id(refRdfId);
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = refRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bladegirl();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-93);
    playerCh1->set_y(100);
    playerCh1->set_speed(10);
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(100);
    playerCh1->set_species_id(playerCh1Species);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = refRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.bountyhunter();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(50);
    playerCh2->set_y(100);
    playerCh2->set_speed(10);
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(100);
    playerCh2->set_species_id(playerCh2Species);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    refRdf->set_npc_id_counter(npcIdCounter);
    refRdf->set_bullet_id_counter(bulletIdCounter);
    refRdf->set_pickable_id_counter(pickableIdCounter);

    return refRdf;
}

void DebugLogCb(const char* message, int color, int size) {
    std::cout << message << std::endl;
}

std::map<int, uint64_t> testCmds1 = {
    {0, 0},
    {60, 0},
    {64, 32},
    {65, 0},
    {227, 0},
    {228, 16},
    {232, 16},
    {248, 3},
    {252, 16},
    {253, 16},
    {260, 0},
    {699, 0},
    {700, 256},
    {720, 3},
    {750, 3},
    {754, 19},
    {758, 3},
    {766, 3},
    {768, 3},
    {772, 19},
    {776, 3},
    {780, 3},
    {784, 3},
    {788, 3},
    {792, 3},
    {796, 3},
    {800, 20},
    {804, 4},
    {808, 4},
    {812, 4},
    {816, 4},
    {832, 4},
    {834, 20},
    {836, 20},
    {848, 4},
    {852, 4},
    {856, 4},
    {860, 4},
    {864, 4},
    {868, 4},
    {1200, 0}
};

std::map<int, uint64_t> testCmds2 = {
    {0, 3},
    {50, 3},
    {56, 3},
    {60, 3},
    {64, 35},
    {68, 3},
    {72, 0},
    {227, 0},
    {228, 3},
    {232, 3},
    {320, 3},
    {324, 35},
    {328, 35},
    {332, 3},
    {360, 3},
    {364, 0},
    {699, 0},
    {700, 256},
    {720, 3},
    {750, 3},
    {754, 19},
    {758, 3},
    {766, 3},
    {768, 3},
    {772, 20},
    {776, 4},
    {780, 4},
    {784, 4},
    {788, 4},
    {792, 4},
    {796, 20},
    {1200, 0}
};

std::map<int, uint64_t> testCmds4 = {
    {0, 3},
    {227, 0},
    {228, 16},
    {231, 16},
    {251, 0},
    {252, 16},
    {699, 0},
    {700, 20},
    {720, 4},
    {739, 4},
    {740, 20},
    {770, 4},
    {775, 4},
    {790, 20},
    {795, 4},
    {820, 20},
    {821, 4},
    {910, 4},
    {1100, 4},
    {1200, 0}
};

std::map<int, uint64_t> testCmds8 = {
    {0, 0},
    {60, 0},
    {64, 32},
    {65, 0},
    {70, 3},
    {96, 3},
    {512, 3},
    {513, 19},
    {540, 3},
    {580, 3},
    {581, 0}
};

std::map<int, uint64_t> testCmds9 = {
    {0, 3},
    {59, 3},
    {60, 0},
    {64, 4},
    {119, 4},
    {120, 0},
    {180, 0},
    {227, 0},
    {228, 32},
    {229, 0},
    {300, 32},
    {301, 0},
    {420, 32},
    {421, 0},
    {699, 32},
    {700, 0},
    {720, 4},
    {739, 4},
    {740, 20},
    {760, 4},
    {780, 20},
    {781, 4},
    {820, 20},
    {821, 4},
    {910, 4},
    {1100, 4},
    {1200, 0}
};

std::map<int, uint64_t> testCmds10 = {
    {59, 0},
    {60, 4},
    {179, 4},
    {180, 20},
    {181, 4},
    {220, 4},
    {221, 20},
    {222, 4},
    {249, 4},
    {250, 3},
    {480, 3},
    {2048, 0},
    {9999, 0}
};

std::map<int, uint64_t> testCmds11 = {
    {0, 3},
    {32, 3},
    {40, 3},
    {44, 0},
    {160, 4}, // toGenIfdId=40
    {163, 4}, // toGenIfdId=40
    {164, 4}, // toGenIfdId=41
    {166, 4}, // toGenIfdId=41
    {167, 20}, // toGenIfdId=41, [WARNING] Intentionally trigger a self-input-induced rollback
    {191, 0},
    {192, 3},
    {200, 3},
    {220, 4},
    {240, 0},
    {360, 0}
};

std::map<int, uint64_t> testCmds12 = {
    {0, 3},
    {32, 0},
    {39, 0},
    {40, 32},
    {41, 0},
    {59, 0}, 
    {60, 32}, 
    {61, 0}, 
    {69, 0}, 
    {70, 32}, 
    {71, 0} 
};

std::map<int, uint64_t> testCmds13 = {
    {0, 0},
    {8, 0},
    {9, 0},
    {16, 3},
    {58, 3}, 
    {59, 0}, 
    {60, 32}, 
    {61, 0}, 
    {69, 0}, 
    {70, 32}, 
    {71, 0},
    {99, 0},
    {100, 256},
    {104, 3},
    {108, 3},
    {112, 3},
    {116, 0},
    {199, 0},
    {200, 3},
    {216, 3},
    {220, 19},
    {243, 3},
    {244, 259},
    {248, 3},
    {320, 3},
    {960, 3},
    {964, 3},
    {992, 19},
    {1023, 3},
    {1024, 0},
};

std::map<int, uint64_t> testCmds14 = {
    {0, 3},
    {50, 3}, 
    {51, 0}, 
    {60, 0}, 
    {61, 0}, 
    {67, 0},
    {68, 32},
    {69, 0}, 
    {70, 0}, 
    {71, 0},
    {100, 0},
    {111, 19},
    {110, 0},
    {119, 19},
    {120, 0},
    {122, 0},
    {179, 0},
    {180, 32},
    {181, 0},
    {182, 3},
    {205, 3},
    {206, 0},
    {208, 19},
    {209, 0},
    {210, 3},
    {226, 3},
    {227, 0},
    {228, 19},
    {229, 0},
    {247, 0},
    {248, 4},
    {251, 4},
    {255, 4},
    {256, 0},
    {283, 0},
    {284, 32},
    {285, 0},
    {320, 0},
    {321, 3},
    {340, 3},
    {360, 0},
    {361, 32},
    {362, 0},
    {399, 0},
    {400, 4},
    {435, 4},
    {436, 20},
    {483, 4},
    {484, 20},
    {499, 4},
    {500, 20},
    {539, 4},
    {540, 20},
    {579, 4},
    {580, 20},
    {600, 4},
    {604, 20},
    {635, 4},
    {636, 3},
    {640, 3},
    {644, 35},
    {800, 35},
    {804, 291},
    {808, 0},
    {820, 0},
    {824, 32},
    {944, 32},
    {948, 0},
    {2048, 0}
};

std::map<int, uint64_t> testCmds15 = {
    {0, 3},
    {50, 3}, 
    {51, 0}, 
    {60, 0}, 
    {61, 0}, 
    {67, 0},
    {68, 32},
    {69, 0}, 
    {70, 0}, 
    {71, 0},
    {100, 0},
    {111, 0},
    {110, 0},
    {119, 0},
    {120, 0},
    {122, 0},
    {179, 0},
    {180, 32},
    {181, 0},
    {300, 0},
    {301, 32},
    {302, 0},
    {1024, 0}
};

std::map<int, uint64_t> testCmds16 = {
    {0, 3},
    {59, 3},
    {60, 0},
    {64, 4},
    {119, 4},
    {120, 0},
    {180, 0},
    {227, 0},
    {228, 32},
    {229, 0},
    {300, 32},
    {301, 0},
    {420, 32},
    {421, 0},
    {699, 32},
    {700, 0},
    {720, 4},
    {739, 4},
    {740, 20},
    {760, 4},
    {780, 20},
    {781, 4},
    {820, 20},
    {821, 4},
    {910, 4},
    {1100, 4},
    {1200, 0}
};

std::map<int, uint64_t> testCmds17 = {
    {0, 0},
    {29, 0},
    {30, 3},
    {31, 3},
    {32, 3},
    {33, 3},
    {34, 3},
    {36, 3},
    {41, 3},
    {42, 0},
    {250, 0},
    {253, 0},
    {254, 3},
    {320, 3},
    {360, 3},
    {399, 3},
    {400, 19},
    {404, 3},
    {440, 3},
    {444, 19},
    {460, 19},
    {464, 3},
    {480, 3},
    {484, 0},
    {556, 0},
    {560, 32},
    {1024, 0},
};

std::map<int, uint64_t> testCmds18 = {
    {0, 3},
    {32, 3},
    {40, 35},
    {44, 0},
    {160, 3}, // toGenIfdId=40
    {163, 35}, // toGenIfdId=40, [WARNING] Intentionally trigger a self-input-induced rollback
    {164, 3}, // toGenIfdId=41
    {166, 3}, // toGenIfdId=41
    {167, 19}, // toGenIfdId=41, [WARNING] Intentionally trigger a self-input-induced rollback
    {191, 0},
    {192, 35},
    {200, 3},
    {220, 4},
    {240, 0},
    {360, 0}
};

std::map<int, uint64_t> testCmds19 = {
    {0, 0},
    {63, 0},
    {64, 16},
    {65, 0},
    {83, 0},
    {84, 16},
    {85, 0},
    {143, 0},
    {144, 18},
    {359, 0},
    {360, 16},
    {361, 0},
    {379, 0},
    {380, 16},
    {381, 0},
    {439, 0},
    {440, 3},
    {1023, 3},
    {1024, 0},
};

std::map<int, uint64_t> testCmds20 = {
    {0, 0},
    {67, 0},
    {68, 32},
    {69, 0},
    {70, 0},
    {71, 0},
    {100, 0},
    {111, 0},
    {110, 0},
    {119, 0},
    {120, 32},
    {122, 0},
    {179, 0},
    {180, 32},
    {181, 0},
    {299, 0},
    {300, 32},
    {302, 0},
    {1024, 0}
};

std::map<int, uint64_t> testCmds21 = {
    {0, 0},
};

std::map<int, uint64_t> testCmds22 = {
    {0, 32},
    {240, 32},
    {2048, 0}
};

std::map<int, uint64_t> testCmds23 = {
    {0, 0},
    {32, 0},
    {40, 0},
    {44, 0},
    {67, 0},
    {68, 0}, 
    {72, 32}, 
    {76, 0}, 
    {166, 0}, 
    {167, 0}, 
    {191, 0},
    {192, 0},
    {200, 0},
    {220, 0},
    {240, 0},
    {360, 0}
};

std::map<int, uint64_t> testCmds24 = {
    {0, 0},
    {63, 0},
    {64, 32},
    {83, 0},
    {84, 259},
    {127, 0}, 
    {128, 32}, 
    {147, 0}, 
    {148, 32}, 
    {167, 0}, 
    {168, 32}, 
    {187, 0}, 
    {188, 32}, 
    {207, 0}, 
    {208, 32}, 
    {227, 0}, 
    {228, 32}, 
    {247, 0}, 
    {248, 32}, 
    {267, 0}, 
    {268, 32}, 
    {287, 0}, 
    {288, 32}, 
    {307, 0}, 
    {308, 32}, 
    {327, 0}, 
    {328, 32}, 
    {347, 0}, 
    {348, 32}, 
    {367, 0}, 
    {368, 32}, 
    {387, 0}, 
    {388, 32}, 
    {407, 0},
    {408, 32},
    {427, 0},
    {428, 32},
    {447, 0},
    {448, 32},
    {1023, 0},
    {1024, 32},
    {2048, 0}, 
};

std::map<int, uint64_t> testCmds25 = {
    {0, 0},
    {459, 0},
    {460, 259},
    {447, 0},
    {499, 0},
    {500, 256},
    {2048, 0},
};

std::map<int, uint64_t> testCmds26 = {
    {0, 0},
    {99, 0},
    {100, 3},
    {239, 3},
    {240, 259},
    {241, 0},
    {2048, 0},
};

std::map<int, uint64_t> testCmds27 = {
    {0, 36},
    {23, 36},
    {24, 32},
    {63, 36},
    {64, 288},
    {65, 35},
    {79, 35},
    {80, 35},
    {83, 35},
    {84, 35},
    {149, 35},
    {150, 35},
    {151, 32},
    {239, 32},
    {240, 0},
    {241, 0},
    {2048, 0},
};

std::map<int, uint64_t> testCmds28 = {
    {0, 0},
    {199, 0},
    {200, 3}, // Follow the fled npc1
    {259, 3},
    {260, 0},
    {361, 0},
    {2048, 0},
};

std::map<int, uint64_t> testCmds29 = {
    {0, 0},
    {99, 0},
    {100, 0},
    {239, 0},
    {240, 32},
    {241, 0},
    {248, 3}, // Move over to trigger NPC reaction
    {750, 3}, // Around the time NPC1 got "NOT_ENOUGH_MP" reaction
    {920, 3},
    {921, 0},
    {2048, 0},
};

std::map<int, uint64_t> testCmds30 = {
    {0, 0},
    {99, 0},
    {100, 0},
    {239, 0},
    {240, 0},
    {241, 0},
    {299, 0},
    {399, 0},
    {400, 0},
    {520, 0},
    {521, 0},
    {919, 0},
    {920, 0},
    {921, 0},
    {2048, 0},
};

std::map<int, uint64_t> testCmds31 = {
    {0, 0},
    {67, 0},
    {68, 32},
    {69, 0},
    {70, 0},
    {71, 0},
    {100, 0},
    {111, 0},
    {110, 0},
    {119, 0},
    {120, 32},
    {122, 0},
    {179, 0},
    {180, 32},
    {181, 0},
    {299, 0},
    {300, 32},
    {302, 0},
    {399, 0},
    {400, 32},
    {479, 0},
    {480, 32},
    {481, 0},
    {599, 0},
    {600, 32},
    {601, 0},
    {1024, 0}
};

std::map<int, uint64_t> testCmds32 = {
    {0, 0},
    {7, 0},
    {8, 3},
    {299, 3},
    {300, 0},
    {1024, 0}
};

std::map<int, uint64_t> testCmds33 = {
    {0, 0},
    {399, 0},
    {400, 3},   
    {799, 3},
    {800, 0},
    {1024, 0}
};

std::map<int, uint64_t> testCmds34 = {
    {0, 0},
    {32, 3},
    {50, 3},   
    {51, 0},
    {127, 0},
    {128, 512},
    {129, 0},
    {327, 0},
    {328, 512},
    {379, 0},
    {380, 0},
    {399, 0},
    {400, 32},
    {401, 0},
    {1024, 0}
};

std::map<int, uint64_t> testCmds35 = {
    {0, 0},
    {32, 3},
    {50, 3},
    {51, 0},
    {127, 0},
    {128, 512},
    {129, 0},
    {327, 0},
    {328, 512},
    {379, 0},
    {380, 0},
    {399, 0},
    {400, 32},
    {401, 0},
    {1024, 0}
};

std::map<int, uint64_t> testCmds36 = {
    {0, 0},
    {159, 0},
    {160, 32},
    {161, 0},
    {399, 0},
    {400, 32},
    {401, 0},
    {1024, 0},
};

std::map<int, uint64_t> testCmds37 = {
    {0, 0},
    {63, 0},
    {64, 1},
    {270, 1},
    {271, 0},
    {272, 4},
    {280, 4},
    {281, 0},
    {290, 1},
    {400, 1},
    {401, 0},
    {1024, 0},
};

std::map<int, uint64_t> testCmds76 = {
    {0, 0},
    {63, 0},
    {64, 1},
    {294, 1},
    {295, 0},
    {1024, 0},
};

std::map<int, uint64_t> testCmds38 = {
    {0, 0},
    {59, 0},
    {60, 3},
    {99, 3},
    {100, 19},
    {104, 3},
    {108, 3},
    {119, 3},
    {120, 19},
    {127, 3},
    {128, 3},
    {129, 3},
    {135, 3},
    {136, 19},
    {139, 3},
    {140, 3},
    {239, 3},
    {240, 19},
    {241, 0},
    {299, 0},
    {300, 16},
    {301, 0},
    {399, 0},
    {400, 4},
    {439, 4},
    {440, 256},
    {441, 4},
    {500, 4},
    {504, 0},
    {1024, 0},
    {2048, 0},
};

std::map<int, uint64_t> testCmds39 = {
    {0, 0},
    {3, 0},
    {4, 3},
    {99, 3},
    {100, 8}, // Press stairs-intention button and walk back
    {249, 8}, 
    {250, 5}, // Hold stairs-intention button, then turn-around to walk up stairs
    {449, 5},
    {450, 4}, // Release stairs-intention button, turn-around to test n-type stairs
    {599, 4}, 
    {600, 3}, // Keep stairs-intention button released, turn-around to test n-type stairs again
    {799, 3},
    {800, 8}, // Hold stairs-intention button, then turn-around to walk down stairs
    {1023, 8},
    {1024, 4},
    {1037, 4},
    {1048, 3},
    {1071, 3},
    {1072, 2},
    {1075, 2},
    {1076, 0},
    {1280, 0},
};

std::map<int, uint64_t> testCmds40 = {
    {0, 0},
    {3, 0},
    {4, 4},
    {99, 4},
    {319, 4}, 
    {320, 3}, 
    {599, 3},
    {600, 5},
    {799, 5},
    {800, 0},
    {803, 0},
    {804, 16},
    {807, 16},
    {808, 0},
    {839, 0},
    {840, 3},
    {999, 3},
    {1000, 0},
    {1024, 0},
};

std::map<int, uint64_t> testCmds41 = {
    {0, 0},
    {3, 0},
    {4, 0},
    {99, 0},
    {100, 3},
    {199, 3},
    {200, 0},
    {203, 0},
    {204, 4},
    {229, 4},
    {230, 20},
    {231, 4},
    {259, 4},
    {260, 4},
    {264, 20},
    {268, 4},
    {299, 4},
    {300, 20},
    {339, 4},
    {340, 20},
    {379, 4},
    {380, 20},
    {399, 4},
    {400, 3},
    {419, 3},
    {420, 0},
    {423, 0},
    {424, 32},
    {1000, 0},
    {1024, 0},
};

std::map<int, uint64_t> testCmds42 = {
    {0, 0},
    {3, 0},
    {4, 0},
    {99, 0},
    {100, 16},
    {101, 0},
    {129, 0},
    {130, 16}, // Air jump
    {131, 0}, 
    {159, 0}, 
    {160, 34}, // PatternDownB
    {161, 0},
    {200, 0},
    {209, 0},
    {210, 3},
    {229, 3},
    {230, 19},
    {231, 3},
    {243, 3},
    {244, 16},
    {245, 0},
    {255, 0},
    {256, 34},
    {261, 0},
    {289, 0},
    {290, 0},
    {291, 0},
    {309, 0},
    {310, 0},
    {311, 0},
    {1000, 0},
    {1024, 0},
};

std::map<int, uint64_t> testCmds43 = {
    {0, 0},
    {3, 0},
    {4, 0},
    {39, 0},
    {40, 0},
    {63, 0},
    {64, 3},
    {89, 3},
    {90, 0},
    {119, 0},
    {120, 3},
    {157, 3},
    {158, 0},
    {159, 0},
    {160, 32},
    {161, 0},
    {179, 0},
    {180, 32},
    {181, 3},
    {199, 3},
    {200, 32},
    {201, 0},
    {1000, 0},
    {1024, 0},
};

std::map<int, uint64_t> testCmds44 = {
    {0, 0},
    {63, 0},
    {64, 3},
    {65, 3},
    {83, 3},
    {84, 3},
    {143, 3},
    {144, 19},
    {147, 3},
    {148, 3},
    {150, 3},
    {159, 3},
    {160, 0},
    {359, 0},
    {360, 0},
    {361, 0},
    {379, 0},
    {380, 0},
    {381, 0},
    {439, 0},
    {440, 3},
    {599, 3},
    {600, 0},
    {1023, 0},
    {1024, 0},
};

uint64_t getSelfCmdByRdfId(std::map<int, uint64_t>& testCmds, int rdfId) {
    auto it = testCmds.lower_bound(rdfId);
    if (it == testCmds.end()) {
        --it;
    }
    return it->second;
}

uint64_t getSelfCmdByIfdId(std::map<int, uint64_t>& testCmds, int ifdId) {
    int rdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(ifdId);
    return getSelfCmdByRdfId(testCmds, rdfId);
}

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs1; // key is "timerRdfId"; random order of "UpsyncSnapshot.st_ifd_id", relatively big packet loss 
std::unordered_map<int, DownsyncSnapshot*> incomingDownsyncSnapshots1; // key is "timerRdfId"; non-descending order of "DownsyncSnapshot.st_ifd_id" (see comments on "inputBufferLock" in "joltc_api.h"), relatively small packet loss

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs2;
std::unordered_map<int, DownsyncSnapshot*> incomingDownsyncSnapshots2; 

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs3;
std::unordered_map<int, DownsyncSnapshot*> incomingDownsyncSnapshots3; 

std::unordered_map<int, DownsyncSnapshot*> incomingDownsyncSnapshots4; 

std::unordered_map<int, DownsyncSnapshot*> incomingDownsyncSnapshots5;

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs6Intime;
std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs6Rollback;

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs7Intime;
std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs7Rollback;

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs10;  
std::unordered_map<int, DownsyncSnapshot*> incomingDownsyncSnapshots10; 

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs11Intime;
std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs11Rollback;

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs12Intime;

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs14Intime;

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs18Intime;
std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs18Rollback;

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs21; 
std::unordered_map<int, DownsyncSnapshot*> incomingDownsyncSnapshots21;

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs23Intime;
std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs23Rollback;

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs37Intime;

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs76Intime;

void initTest1Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    // incomingUpsyncSnapshotReqs1
    {
        int receivedTimerRdfId = 120;
        int receivedEdIfdId = 26;
        int receivedStIfdId = 13;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        
        incomingUpsyncSnapshotReqs1[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 155;
        int receivedEdIfdId = 13;
        int receivedStIfdId = 0;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        int mid = 6;
        for (int ifdId = receivedStIfdId; ifdId < mid; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        for (int ifdId = mid; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(19);
        }
        incomingUpsyncSnapshotReqs1[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 500;
        int receivedEdIfdId = 60;
        int receivedStIfdId = 29;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        int mid = 44;
        for (int ifdId = receivedStIfdId; ifdId < mid; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        for (int ifdId = mid; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(20);
        }
        incomingUpsyncSnapshotReqs1[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 560;
        int receivedEdIfdId = 29;
        int receivedStIfdId = 26;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(2);
        }
        incomingUpsyncSnapshotReqs1[receivedTimerRdfId] = req;
    }
    // incomingDownsyncSnapshots1
    {
        int receivedTimerRdfId = 180;
        int receivedEdIfdId = 26;
        int receivedStIfdId = 0;
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds1, ifdId));
            ifdBatch->add_input_list(
                6 > ifdId ?
                4
                :
                (13 > ifdId ? 4 : 19)
            );
        }
        incomingDownsyncSnapshots1[receivedTimerRdfId] = srvDownsyncSnapshot;
    }
    {
        int receivedTimerRdfId = 570;
        int receivedEdIfdId = 58;
        int receivedStIfdId = 26;
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds1, ifdId));
            ifdBatch->add_input_list(
                29 > ifdId ?
                2
                :
                (44 > ifdId ? 4 : 20)
            );
        }
        incomingDownsyncSnapshots1[receivedTimerRdfId] = srvDownsyncSnapshot;
    }
}

void initTest2Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    // incomingUpsyncSnapshotReqs2
    {
        int receivedTimerRdfId = 120;
        int receivedEdIfdId = 26;
        int receivedStIfdId = 13;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        incomingUpsyncSnapshotReqs2[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 155;
        int receivedEdIfdId = 13;
        int receivedStIfdId = 0;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        int mid = 6;
        for (int ifdId = receivedStIfdId; ifdId < mid; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        for (int ifdId = mid; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(19);
        }
        incomingUpsyncSnapshotReqs2[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 500;
        int receivedEdIfdId = 60;
        int receivedStIfdId = 29;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        int mid = 44;
        for (int ifdId = receivedStIfdId; ifdId < mid; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        for (int ifdId = mid; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(20);
        }
        incomingUpsyncSnapshotReqs2[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 560;
        int receivedEdIfdId = 29;
        int receivedStIfdId = 26;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(2);
        }
        incomingUpsyncSnapshotReqs2[receivedTimerRdfId] = req;
    }
    // incomingDownsyncSnapshots2
    {
        int receivedTimerRdfId = 180;
        int receivedEdIfdId = 26;
        int receivedStIfdId = 0;
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds1, ifdId));
            ifdBatch->add_input_list(
                6 > ifdId ?
                4
                :
                (13 > ifdId ? 4 : 19)
            );
        }
        incomingDownsyncSnapshots2[receivedTimerRdfId] = srvDownsyncSnapshot;
    }
    {
        int receivedTimerRdfId = 571;
        int refRdfId = 1100;
        int receivedEdIfdId = BaseBattle::ConvertToDelayedInputFrameId(refRdfId)  - 2; // a slightly smaller "receivedEdIfdId" than "ConvertToDelayedInputFrameId(refRdfId)" such that frontend would have to prefab self cmd after reception.
        int receivedStIfdId = receivedEdIfdId - 20;
        int mid = ((receivedStIfdId + receivedEdIfdId) >> 1);
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds1, ifdId));
            ifdBatch->add_input_list(
                mid > ifdId ?
                19
                :
                (mid+3 > ifdId ? 0 : 19)
            );
        }
        incomingDownsyncSnapshots2[receivedTimerRdfId] = srvDownsyncSnapshot;
        RenderFrame* refRdf = mockRefRdf(refRdfId, theAllocator);
        srvDownsyncSnapshot->set_ref_rdf_id(refRdfId);
        srvDownsyncSnapshot->set_allocated_ref_rdf(refRdf);
    }
}

void initTest3Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    // incomingUpsyncSnapshotReqs3
    {
        int receivedTimerRdfId = 120;
        int receivedEdIfdId = 26;
        int receivedStIfdId = 13;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        incomingUpsyncSnapshotReqs3[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 155;
        int receivedEdIfdId = 13;
        int receivedStIfdId = 0;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        int mid = 6;
        for (int ifdId = receivedStIfdId; ifdId < mid; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        for (int ifdId = mid; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(19);
        }
        incomingUpsyncSnapshotReqs3[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 500;
        int receivedEdIfdId = 60;
        int receivedStIfdId = 29;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        int mid = 44;
        for (int ifdId = receivedStIfdId; ifdId < mid; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        for (int ifdId = mid; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(20);
        }
        incomingUpsyncSnapshotReqs3[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 560;
        int receivedEdIfdId = 29;
        int receivedStIfdId = 26;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(2);
        }
        incomingUpsyncSnapshotReqs3[receivedTimerRdfId] = req;
    }
    // incomingDownsyncSnapshots3
    {
        int receivedTimerRdfId = 180;
        int receivedEdIfdId = 26;
        int receivedStIfdId = 0;
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds1, ifdId));
            ifdBatch->add_input_list(
                6 > ifdId ?
                4
                :
                (13 > ifdId ? 4 : 19)
            );
        }
        incomingDownsyncSnapshots3[receivedTimerRdfId] = srvDownsyncSnapshot;
    }
    {
        int receivedTimerRdfId = 800;
        int refRdfId = 780;
        int receivedEdIfdId = BaseBattle::ConvertToDelayedInputFrameId(refRdfId) - 3;
        int receivedStIfdId = 30;
        int mid = ((receivedStIfdId + receivedEdIfdId) >> 1);
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds1, ifdId));
            ifdBatch->add_input_list(
                mid > ifdId ?
                19
                :
                (mid+3 > ifdId ? 0 : 19)
            );
        }
        incomingDownsyncSnapshots3[receivedTimerRdfId] = srvDownsyncSnapshot;
        RenderFrame* refRdf = mockRefRdf(refRdfId, theAllocator);
        srvDownsyncSnapshot->set_ref_rdf_id(refRdfId);
        srvDownsyncSnapshot->set_allocated_ref_rdf(refRdf);
    }
}

void initTest4Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    // incomingDownsyncSnapshots4
    {
        int receivedEdIfdId = 4;
        int receivedStIfdId = 0;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedEdIfdId - 1) - 1; // A few rdfs after the last self-input generation, right before being used
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds4, ifdId));
            ifdBatch->add_input_list(
                6 > ifdId ?
                4
                :
                (13 > ifdId ? 4 : 19)
            );
        }
        int refRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(receivedEdIfdId - 1) + 1;
        srvDownsyncSnapshot->set_ref_rdf_id(refRdfId);
        srvDownsyncSnapshot->set_allocated_ref_rdf(mockRefRdf(refRdfId, theAllocator));
        /*
        A snatched rdf's step result must come from the snapshot too, otherwise the frontend keeps its locally predicted
        one (a stale aiming ray) while the frame is the host's.
        */
        StepResult* refStepResult = srvDownsyncSnapshot->mutable_ref_step_result();
        refStepResult->set_aiming_ray_count(1);
        AimingRay* refRay = refStepResult->add_aiming_rays();
        refRay->set_offender_ud(0x123456789ull);
        refRay->set_offender_udt(2);
        refRay->set_st_x(1.5f);
        refRay->set_st_y(2.25f);
        refRay->set_ed_x(-3.5f);
        refRay->set_ed_y(3.75f);
        Trigger* refFulfilledTrigger = refStepResult->add_fulfilled_triggers();
        refFulfilledTrigger->set_id(7);
        refFulfilledTrigger->set_group_id(3);
        refFulfilledTrigger->set_frames_to_fire(5);
        refStepResult->set_fulfilled_triggers_cnt(1);
        refStepResult->add_prepared_trigger_uds(0xFEDCBA987ull);
        refStepResult->set_prepared_trigger_uds_cnt(1);
        incomingDownsyncSnapshots4[receivedTimerRdfId] = srvDownsyncSnapshot;
    }
}

void initTest5Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    // incomingDownsyncSnapshots5
    {
        int receivedTimerRdfId = 180;
        int receivedEdIfdId = 26;
        int receivedStIfdId = 0;
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds1, ifdId));
            ifdBatch->add_input_list(
                6 > ifdId ?
                4
                :
                (13 > ifdId ? 4 : 19)
            );
        }
        incomingDownsyncSnapshots5[receivedTimerRdfId] = srvDownsyncSnapshot;
    }
    {
        int receivedTimerRdfId = 570;
        int receivedEdIfdId = 58;
        int receivedStIfdId = 26;
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds1, ifdId));
            ifdBatch->add_input_list(
                29 > ifdId ?
                2
                :
                (44 > ifdId ? 4 : 20)
            );
        }
        incomingDownsyncSnapshots5[receivedTimerRdfId] = srvDownsyncSnapshot;
    }
}

void initTest6Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    // Intime reference inputs
    {
        int receivedEdIfdId = 13;
        int receivedStIfdId = 0;
        int receivedTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        int mid = 6;
        peerUpsyncSnapshot->add_cmd_list(0);
        for (int ifdId = 1; ifdId < mid; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        for (int ifdId = mid; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(19);
        }
        incomingUpsyncSnapshotReqs6Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 26;
        int receivedStIfdId = 13;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)-1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        incomingUpsyncSnapshotReqs6Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 29;
        int receivedStIfdId = 26;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)-1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(2);
        }
        incomingUpsyncSnapshotReqs6Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 60;
        int receivedStIfdId = 29;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)-1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        int mid = 44;
        for (int ifdId = receivedStIfdId; ifdId < mid; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        for (int ifdId = mid; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(20);
        }
        incomingUpsyncSnapshotReqs6Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 61;
        int receivedStIfdId = 60;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)-1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs6Intime[receivedTimerRdfId] = req;
    }
/////////////////////////////////////////////////////////////////////////////////////////
    {
        int receivedTimerRdfId = 120;
        int receivedEdIfdId = 26;
        int receivedStIfdId = 13;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        incomingUpsyncSnapshotReqs6Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 155;
        int receivedEdIfdId = 13;
        int receivedStIfdId = 0;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        int mid = 6;
        peerUpsyncSnapshot->add_cmd_list(0);
        for (int ifdId = 1; ifdId < mid; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        for (int ifdId = mid; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(19);
        }
        incomingUpsyncSnapshotReqs6Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 300;
        int receivedEdIfdId = 60;
        int receivedStIfdId = 29;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        int mid = 44;
        for (int ifdId = receivedStIfdId; ifdId < mid; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        for (int ifdId = mid; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(20);
        }
        incomingUpsyncSnapshotReqs6Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 320;
        int receivedEdIfdId = 29;
        int receivedStIfdId = 26;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(2);
        }
        incomingUpsyncSnapshotReqs6Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 330;
        int receivedEdIfdId = BaseBattle::ConvertToDelayedInputFrameId(380-1)+1;
        int receivedStIfdId = 60;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs6Rollback[receivedTimerRdfId] = req;
    }
}

void initTest7Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    // Intime reference inputs
    {
        int receivedEdIfdId = 16;
        int receivedStIfdId = 0;
        int receivedTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        peerUpsyncSnapshot->add_cmd_list(0);
        for (int ifdId = 1; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs7Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 18;
        int receivedStIfdId = 16;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)-1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        incomingUpsyncSnapshotReqs7Intime[receivedTimerRdfId] = req;
    }
/////////////////////////////////////////////////////////////////////////////////////////
    {
        int receivedEdIfdId = 16;
        int receivedStIfdId = 0;
        int receivedTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        peerUpsyncSnapshot->add_cmd_list(0);
        for (int ifdId = 1; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs7Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 18;
        int receivedStIfdId = 16;
        int receivedTimerRdfId = 68;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        incomingUpsyncSnapshotReqs7Rollback[receivedTimerRdfId] = req;
    }
}

void initTest8Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto blacksaber1VisionTestStartRdf = mockBlacksaber1VisionTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(blacksaber1VisionTestStartRdf);
}

void initTest9Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockSliderTrapTestStartRdf1(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    auto trapConfigFromTiled1 = initializerMapData->add_trap_config_from_tile_list();
    Vec3 initVel(3.f * globalPrimitiveConsts->battle_dynamics_fps(), 0.f, 0);
    trapConfigFromTiled1->set_id(startRdf->dynamic_traps(0).id());
    trapConfigFromTiled1->set_tpt(startRdf->dynamic_traps(0).tpt());
    trapConfigFromTiled1->set_linear_speed(initVel.Length());
    trapConfigFromTiled1->set_box_half_size_x(50.f);
    trapConfigFromTiled1->set_box_half_size_y(50.f);
    trapConfigFromTiled1->set_init_q_x(0);
    trapConfigFromTiled1->set_init_q_y(0);
    trapConfigFromTiled1->set_init_q_z(0);
    trapConfigFromTiled1->set_init_q_w(1);

    trapConfigFromTiled1->set_init_linear_vel_x(initVel.GetX());
    trapConfigFromTiled1->set_init_linear_vel_y(initVel.GetY());
    trapConfigFromTiled1->set_init_linear_vel_z(initVel.GetZ());


    trapConfigFromTiled1->set_init_x(0);
    trapConfigFromTiled1->set_init_y(1500);
    trapConfigFromTiled1->set_init_z(0);

    trapConfigFromTiled1->set_cooldown_rdf_count(120);
    trapConfigFromTiled1->set_linear_limit_1(-500.0f);
    trapConfigFromTiled1->set_linear_limit_2(+500.0f);
}

void initTest10Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    // incomingUpsyncSnapshotReqs10
    {
        int receivedEdIfdId = 3;
        int receivedStIfdId = 0;
        int receivedTimerRdfId = 8;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }

        incomingUpsyncSnapshotReqs10[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 60;
        int receivedStIfdId = 3;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)+5; //19
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        
        incomingUpsyncSnapshotReqs10[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 67;
        int receivedStIfdId = 60;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)+2; // 244, such that we're half-way in using an obsolete and incorrectly predicted input of peerJoinIndex==2
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(2);
        }
        
        incomingUpsyncSnapshotReqs10[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 76;
        int receivedStIfdId = 67;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)-1; // 269
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        
        incomingUpsyncSnapshotReqs10[receivedTimerRdfId] = req;
        // Kindly note that ifdId=75 will be first used by rdfId=302, last used by rdfId=305
    }
    {
        int receivedEdIfdId = 77;
        int receivedStIfdId = 76; // first used by rdfId=306, last used by rdfId=309
        int receivedTimerRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(receivedStIfdId)+6; // 315
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(3); // [WARNING] Intentionally contradicting the earlier arrived "20" in "incomingDownsyncSnapshots10"
        }
        
        incomingUpsyncSnapshotReqs10[receivedTimerRdfId] = req;
    }

    // incomingDownsyncSnapshots10
    {
        int receivedEdIfdId = 3;
        int receivedStIfdId = 0;
        int receivedTimerRdfId = 10;
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds10, ifdId));
            ifdBatch->add_input_list(0);
        }
        incomingDownsyncSnapshots10[receivedTimerRdfId] = srvDownsyncSnapshot;
    }
    {
        int receivedEdIfdId = 60;
        int receivedStIfdId = 3;
        int receivedTimerRdfId = 18;
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds10, ifdId));
            ifdBatch->add_input_list(0);
        }
        incomingDownsyncSnapshots10[receivedTimerRdfId] = srvDownsyncSnapshot;
    }
    {
        int receivedEdIfdId = 67;
        int receivedStIfdId = 60;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)+5; // 247
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds1, ifdId));
            ifdBatch->add_input_list(2);
        }
        incomingDownsyncSnapshots10[receivedTimerRdfId] = srvDownsyncSnapshot;
    }
    {
        int receivedEdIfdId = 76; 
        int receivedStIfdId = 67;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)+5; // 275
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds1, ifdId));
            ifdBatch->add_input_list(4);
        }
        incomingDownsyncSnapshots10[receivedTimerRdfId] = srvDownsyncSnapshot;
        // Kindly note that ifdId=75 will be first used by rdfId=302, last used by rdfId=305
    }
    {
        int receivedEdIfdId = 77;
        int receivedStIfdId = 76; // first used by rdfId=306, last used by rdfId=309
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)+2; // 308, such that we're half-way in using an obsolete and incorrectly predicted input of peerJoinIndex==2
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds1, ifdId));
            ifdBatch->add_input_list(20);
        }
        incomingDownsyncSnapshots10[receivedTimerRdfId] = srvDownsyncSnapshot;
    }
}

void initTest11Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockRollbackChasingAlignTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    {
        int receivedEdIfdId = 2;
        int receivedStIfdId = 0;
        int receivedTimerRdfId = globalPrimitiveConsts->starting_render_frame_id()+2;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs11Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 6;
        int receivedStIfdId = 2;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)-1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        incomingUpsyncSnapshotReqs11Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 17;
        int receivedStIfdId = 6;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)-1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs11Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 33;
        int receivedStIfdId = 17;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(19);
        }
        incomingUpsyncSnapshotReqs11Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 48;
        int receivedStIfdId = 33;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs11Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 60;
        int receivedStIfdId = 48;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(20);
        }
        incomingUpsyncSnapshotReqs11Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 128;
        int receivedStIfdId = 60;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs11Intime[receivedTimerRdfId] = req;
    }
/////////////////////////////////////////////////////////////////////////////////////////
    {
        int receivedTimerRdfId = 240;
        int receivedEdIfdId = 6;
        int receivedStIfdId = 2;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        incomingUpsyncSnapshotReqs11Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 280;
        int receivedEdIfdId = 2;
        int receivedStIfdId = 0;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs11Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 320;
        int receivedEdIfdId = 17;
        int receivedStIfdId = 6;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs11Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 360;
        int receivedEdIfdId = 128;
        int receivedStIfdId = 60;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs11Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 400;
        int receivedEdIfdId = 33;
        int receivedStIfdId = 17;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(19);
        }
        incomingUpsyncSnapshotReqs11Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 420;
        int receivedEdIfdId = 60;
        int receivedStIfdId = 48;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(20);
        }
        incomingUpsyncSnapshotReqs11Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 480;
        int receivedEdIfdId = 48;
        int receivedStIfdId = 33;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs11Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 640;
        int receivedEdIfdId = BaseBattle::ConvertToDelayedInputFrameId(1024-1)+1;
        int receivedStIfdId = 128;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs11Rollback[receivedTimerRdfId] = req;
    }
}

void initTest12Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockFallenDeathRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    {
        int receivedEdIfdId = 2;
        int receivedStIfdId = 0;
        int receivedTimerRdfId = globalPrimitiveConsts->starting_render_frame_id() + 2;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs12Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 6;
        int receivedStIfdId = 2;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        incomingUpsyncSnapshotReqs12Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 17;
        int receivedStIfdId = 6;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs12Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 33;
        int receivedStIfdId = 17;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(19);
        }
        incomingUpsyncSnapshotReqs12Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 48;
        int receivedStIfdId = 33;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs12Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 60;
        int receivedStIfdId = 48;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(20);
        }
        incomingUpsyncSnapshotReqs12Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 128;
        int receivedStIfdId = 60;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs12Intime[receivedTimerRdfId] = req;
    }
}

void initTest13Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockBladeGirlSkillRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

void initTest14Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockBountyHunterSkillRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    {
        int receivedEdIfdId = 2;
        int receivedStIfdId = 0;
        int receivedTimerRdfId = globalPrimitiveConsts->starting_render_frame_id() + 2;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs14Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 5;
        int receivedStIfdId = 2;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        incomingUpsyncSnapshotReqs14Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 6;
        int receivedStIfdId = 5;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(20);
        }
        incomingUpsyncSnapshotReqs14Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 11;
        int receivedStIfdId = 6;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        incomingUpsyncSnapshotReqs14Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 16;
        int receivedStIfdId = 11;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(3);
        }
        incomingUpsyncSnapshotReqs14Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 17;
        int receivedStIfdId = 16;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs14Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 70;
        int receivedStIfdId = 57;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        incomingUpsyncSnapshotReqs14Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 73;
        int receivedStIfdId = 70;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(20);
        }
        incomingUpsyncSnapshotReqs14Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 74;
        int receivedStIfdId = 73;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs14Intime[receivedTimerRdfId] = req;
    }
    {
        // BladeGirl tries to use BladeHit1 to counter charged pistol bullet, but would fail
        int receivedEdIfdId = 239;
        int receivedStIfdId = 237;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        incomingUpsyncSnapshotReqs14Intime[receivedTimerRdfId] = req;
    }
}

void initTest15Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto victoryTriggerStartRdf = mockVictoryRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(victoryTriggerStartRdf);

    auto triggerConfigFromTiled1 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled1->set_id(victoryTriggerStartRdf->triggers(0).id());
    triggerConfigFromTiled1->set_trt(victoryTriggerStartRdf->triggers(0).trt());
}

void initTest16Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockSliderTrapTestStartRdf2(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    auto trapConfigFromTiled2 = initializerMapData->add_trap_config_from_tile_list();
    Vec3 initVel(-0.4f * globalPrimitiveConsts->battle_dynamics_fps(), -0.3f * globalPrimitiveConsts->battle_dynamics_fps(), 0);
    trapConfigFromTiled2->set_id(startRdf->dynamic_traps(0).id());
    trapConfigFromTiled2->set_tpt(startRdf->dynamic_traps(0).tpt());
    trapConfigFromTiled2->set_linear_speed(initVel.Length());
    trapConfigFromTiled2->set_box_half_size_x(100.f);
    trapConfigFromTiled2->set_box_half_size_y(20.f);
    trapConfigFromTiled2->set_init_q_x(0);
    trapConfigFromTiled2->set_init_q_y(0);
    trapConfigFromTiled2->set_init_q_z(0);
    trapConfigFromTiled2->set_init_q_w(1);

    trapConfigFromTiled2->set_init_linear_vel_x(initVel.GetX());
    trapConfigFromTiled2->set_init_linear_vel_y(initVel.GetY());
    trapConfigFromTiled2->set_init_linear_vel_z(initVel.GetZ());


    trapConfigFromTiled2->set_init_x(+0);
    trapConfigFromTiled2->set_init_y(2000);
    trapConfigFromTiled2->set_init_z(0);

    trapConfigFromTiled2->set_cooldown_rdf_count(10);
    trapConfigFromTiled2->set_linear_limit_1(-100.f);
    trapConfigFromTiled2->set_linear_limit_2(+100.0f);
}

void initTest17Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockSliderTrapTestStartRdf3(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    auto trapConfigFromTiled1 = initializerMapData->add_trap_config_from_tile_list();
    Vec3 initVel1(-2.f * globalPrimitiveConsts->battle_dynamics_fps(), 0.f * globalPrimitiveConsts->battle_dynamics_fps(), 0);
    trapConfigFromTiled1->set_id(startRdf->dynamic_traps(0).id());
    trapConfigFromTiled1->set_tpt(startRdf->dynamic_traps(0).tpt());
    trapConfigFromTiled1->set_linear_speed(initVel1.Length());
    trapConfigFromTiled1->set_box_half_size_x(50.f);
    trapConfigFromTiled1->set_box_half_size_y(3.f);
    trapConfigFromTiled1->set_init_q_x(0);
    trapConfigFromTiled1->set_init_q_y(0);
    trapConfigFromTiled1->set_init_q_z(0);
    trapConfigFromTiled1->set_init_q_w(1);
    trapConfigFromTiled1->set_friction(0.3f);

    trapConfigFromTiled1->set_init_linear_vel_x(initVel1.GetX());
    trapConfigFromTiled1->set_init_linear_vel_y(initVel1.GetY());
    trapConfigFromTiled1->set_init_linear_vel_z(initVel1.GetZ());


    trapConfigFromTiled1->set_init_x(0);
    trapConfigFromTiled1->set_init_y(105);
    trapConfigFromTiled1->set_init_z(0);

    trapConfigFromTiled1->set_cooldown_rdf_count(120);
    trapConfigFromTiled1->set_linear_limit_1(-300.0f);
    trapConfigFromTiled1->set_linear_limit_2(+300.0f);

    auto trapConfigFromTiled2 = initializerMapData->add_trap_config_from_tile_list();
    Vec3 initVel2(+1.f * globalPrimitiveConsts->battle_dynamics_fps(), 0.f * globalPrimitiveConsts->battle_dynamics_fps(), 0);
    trapConfigFromTiled2->set_id(startRdf->dynamic_traps(1).id());
    trapConfigFromTiled2->set_tpt(startRdf->dynamic_traps(1).tpt());
    trapConfigFromTiled2->set_linear_speed(initVel2.Length());
    trapConfigFromTiled2->set_box_half_size_x(50.f);
    trapConfigFromTiled2->set_box_half_size_y(20.f);
    trapConfigFromTiled2->set_init_q_x(0);
    trapConfigFromTiled2->set_init_q_y(0);
    trapConfigFromTiled2->set_init_q_z(0);
    trapConfigFromTiled2->set_init_q_w(1);

    trapConfigFromTiled2->set_init_linear_vel_x(initVel2.GetX());
    trapConfigFromTiled2->set_init_linear_vel_y(initVel2.GetY());
    trapConfigFromTiled2->set_init_linear_vel_z(initVel2.GetZ());


    trapConfigFromTiled2->set_init_x(64);
    trapConfigFromTiled2->set_init_y(128);
    trapConfigFromTiled2->set_init_z(0);

    trapConfigFromTiled2->set_cooldown_rdf_count(120);
    trapConfigFromTiled2->set_linear_limit_1(-200.0f);
    trapConfigFromTiled2->set_linear_limit_2(+200.0f);
}

void initTest18Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockRollbackChasingAlignTestStartRdf2(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));

    // [REMINDER] For simplicity in "multi-threaded rollback-chasing", the two sliding-platforms shouldn't overlap along their trajectories

    auto trapConfigFromTiled1 = initializerMapData->add_trap_config_from_tile_list();
    Vec3 initVel1(-2.f * globalPrimitiveConsts->battle_dynamics_fps(), 0.f * globalPrimitiveConsts->battle_dynamics_fps(), 0);
    trapConfigFromTiled1->set_id(startRdf->dynamic_traps(0).id());
    trapConfigFromTiled1->set_tpt(startRdf->dynamic_traps(0).tpt());
    trapConfigFromTiled1->set_linear_speed(initVel1.Length());
    trapConfigFromTiled1->set_box_half_size_x(50.f);
    trapConfigFromTiled1->set_box_half_size_y(20.f);
    trapConfigFromTiled1->set_init_q_x(0);
    trapConfigFromTiled1->set_init_q_y(0);
    trapConfigFromTiled1->set_init_q_z(0);
    trapConfigFromTiled1->set_init_q_w(1);

    trapConfigFromTiled1->set_init_linear_vel_x(initVel1.GetX());
    trapConfigFromTiled1->set_init_linear_vel_y(initVel1.GetY());
    trapConfigFromTiled1->set_init_linear_vel_z(initVel1.GetZ());


    trapConfigFromTiled1->set_init_x(-40);
    trapConfigFromTiled1->set_init_y(105);
    trapConfigFromTiled1->set_init_z(0);

    trapConfigFromTiled1->set_cooldown_rdf_count(120);
    trapConfigFromTiled1->set_linear_limit_1(-20.0f);
    trapConfigFromTiled1->set_linear_limit_2(+20.0f);

    auto trapConfigFromTiled2 = initializerMapData->add_trap_config_from_tile_list();
    Vec3 initVel2(+2.f * globalPrimitiveConsts->battle_dynamics_fps(), 0.f * globalPrimitiveConsts->battle_dynamics_fps(), 0);
    trapConfigFromTiled2->set_id(startRdf->dynamic_traps(1).id());
    trapConfigFromTiled2->set_tpt(startRdf->dynamic_traps(1).tpt());
    trapConfigFromTiled2->set_linear_speed(initVel2.Length());
    trapConfigFromTiled2->set_box_half_size_x(75.f);
    trapConfigFromTiled2->set_box_half_size_y(20.f);
    trapConfigFromTiled2->set_init_q_x(0);
    trapConfigFromTiled2->set_init_q_y(0);
    trapConfigFromTiled2->set_init_q_z(0);
    trapConfigFromTiled2->set_init_q_w(1);

    trapConfigFromTiled2->set_init_linear_vel_x(initVel2.GetX());
    trapConfigFromTiled2->set_init_linear_vel_y(initVel2.GetY());
    trapConfigFromTiled2->set_init_linear_vel_z(initVel2.GetZ());


    trapConfigFromTiled2->set_init_x(+40);
    trapConfigFromTiled2->set_init_y(150);
    trapConfigFromTiled2->set_init_z(0);

    trapConfigFromTiled2->set_cooldown_rdf_count(120);
    trapConfigFromTiled2->set_linear_limit_1(-20.0f);
    trapConfigFromTiled2->set_linear_limit_2(+20.0f);

    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    {
        int receivedEdIfdId = 2;
        int receivedStIfdId = 0;
        int receivedTimerRdfId = globalPrimitiveConsts->starting_render_frame_id()+2;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs18Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 6;
        int receivedStIfdId = 2;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)-1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        incomingUpsyncSnapshotReqs18Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 17;
        int receivedStIfdId = 6;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)-1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs18Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 33;
        int receivedStIfdId = 17;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(19);
        }
        incomingUpsyncSnapshotReqs18Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 48;
        int receivedStIfdId = 33;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs18Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 60;
        int receivedStIfdId = 48;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(20);
        }
        incomingUpsyncSnapshotReqs18Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 128;
        int receivedStIfdId = 60;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs18Intime[receivedTimerRdfId] = req;
    }
/////////////////////////////////////////////////////////////////////////////////////////
    {
        int receivedTimerRdfId = 240;
        int receivedEdIfdId = 6;
        int receivedStIfdId = 2;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(4);
        }
        incomingUpsyncSnapshotReqs18Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 280;
        int receivedEdIfdId = 2;
        int receivedStIfdId = 0;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs18Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 320;
        int receivedEdIfdId = 17;
        int receivedStIfdId = 6;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs18Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 360;
        int receivedEdIfdId = 128;
        int receivedStIfdId = 60;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs18Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 400;
        int receivedEdIfdId = 33;
        int receivedStIfdId = 17;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(19);
        }
        incomingUpsyncSnapshotReqs18Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 420;
        int receivedEdIfdId = 60;
        int receivedStIfdId = 48;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(20);
        }
        incomingUpsyncSnapshotReqs18Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 480;
        int receivedEdIfdId = 48;
        int receivedStIfdId = 33;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs18Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 640;
        int receivedEdIfdId = BaseBattle::ConvertToDelayedInputFrameId(1024-1)+1;
        int receivedStIfdId = 128;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs18Rollback[receivedTimerRdfId] = req;
    }
}

void initTest19Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockSlipJumpStartRdf(theAllocator);
    std::vector<bool> slipJumpOptions(hulls.size(), false);
    slipJumpOptions[1] = true;
    slipJumpOptions[3] = true;
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), slipJumpOptions);
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

void initTest20Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto startRdf = mockNpcSpawnerRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));

    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    auto triggerConfigFromTiled1 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled1->set_id(startRdf->triggers(0).id());
    triggerConfigFromTiled1->set_trt(startRdf->triggers(0).trt());
    triggerConfigFromTiled1->set_box_half_size_x(200.f);
    triggerConfigFromTiled1->set_box_half_size_y(50.f);
    triggerConfigFromTiled1->set_publishing_to_trigger_id_upon_exhausted(startRdf->triggers(2).id());

    auto triggerConfigFromTiled2 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled2->set_id(startRdf->triggers(1).id());
    triggerConfigFromTiled2->set_trt(startRdf->triggers(1).trt());
    triggerConfigFromTiled2->set_delayed_frames((globalPrimitiveConsts->battle_dynamics_fps() >> 1));
    triggerConfigFromTiled2->set_recovery_frames(5*globalPrimitiveConsts->battle_dynamics_fps()); 
    triggerConfigFromTiled2->set_bullet_team_id(3);
    triggerConfigFromTiled2->set_sub_cycle_trigger_frames(20);
    triggerConfigFromTiled2->set_init_q_x(0);
    triggerConfigFromTiled2->set_init_q_y(1);
    triggerConfigFromTiled2->set_init_q_z(0);
    triggerConfigFromTiled2->set_init_q_w(0);
    triggerConfigFromTiled2->set_new_revival_x(startRdf->triggers(1).x());
    triggerConfigFromTiled2->set_new_revival_y(startRdf->triggers(1).y());
    triggerConfigFromTiled2->set_publishing_to_trigger_id_upon_exhausted(startRdf->triggers(0).id());
    // Its own quota is 3, however as it subscribes to a "trts().by_movement" whose "quota" is only 1, this "indi_wave_npc_spawner" will only use the first "characterSpawnerTimeSeq"
    auto* mutableChSpanwerTimeSeq2_1 = triggerConfigFromTiled2->add_character_spawner_time_seq(); 
    mutableChSpanwerTimeSeq2_1->set_cutoff_rdf_id(1);
    mutableChSpanwerTimeSeq2_1->add_species_id_list(chSpecies.blacksaber1_test_with_vision());
    mutableChSpanwerTimeSeq2_1->add_species_id_list(chSpecies.blacksaber1_test_with_vision());

    auto* mutableChSpanwerTimeSeq2_2 = triggerConfigFromTiled2->add_character_spawner_time_seq(); 
    mutableChSpanwerTimeSeq2_2->set_cutoff_rdf_id(2);
    mutableChSpanwerTimeSeq2_2->add_species_id_list(chSpecies.blacksaber1_test_with_vision());
    mutableChSpanwerTimeSeq2_2->add_species_id_list(chSpecies.blacksaber1_test_with_vision());
    mutableChSpanwerTimeSeq2_2->add_species_id_list(chSpecies.blacksaber1_test_with_vision());
    mutableChSpanwerTimeSeq2_2->add_species_id_list(chSpecies.blacksaber1_test_with_vision());

    auto* mutableChSpanwerTimeSeq2_3 = triggerConfigFromTiled2->add_character_spawner_time_seq(); 
    mutableChSpanwerTimeSeq2_3->set_cutoff_rdf_id(3);
    mutableChSpanwerTimeSeq2_3->add_species_id_list(chSpecies.blacksaber1_test_with_vision());

    auto triggerConfigFromTiled3 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled3->set_id(startRdf->triggers(2).id());
    triggerConfigFromTiled3->set_trt(startRdf->triggers(2).trt());
}

void initTest21Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockRollbackChargePredictionRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    // incomingUpsyncSnapshotReqs21
    {
        int receivedTimerRdfId = 120;
        int receivedEdIfdId = 26; 
        int receivedStIfdId = 13;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        
        incomingUpsyncSnapshotReqs21[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 155;
        int receivedEdIfdId = 13;
        int receivedStIfdId = 0;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        int mid = 6;
        for (int ifdId = receivedStIfdId; ifdId < mid; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        for (int ifdId = mid; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        incomingUpsyncSnapshotReqs21[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 500;
        int receivedEdIfdId = 60;
        int receivedStIfdId = 29;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        int mid = 44;
        for (int ifdId = receivedStIfdId; ifdId < mid; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        for (int ifdId = mid; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        incomingUpsyncSnapshotReqs21[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 560;
        int receivedEdIfdId = 29;
        int receivedStIfdId = 26;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        incomingUpsyncSnapshotReqs21[receivedTimerRdfId] = req;
    }
    // incomingDownsyncSnapshots21
    {
        int receivedTimerRdfId = 180;
        int receivedEdIfdId = 26;
        int receivedStIfdId = 0;
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds1, ifdId));
            ifdBatch->add_input_list(32);
        }
        incomingDownsyncSnapshots21[receivedTimerRdfId] = srvDownsyncSnapshot;
    }
    {
        int receivedTimerRdfId = 570;
        int receivedEdIfdId = 58;
        int receivedStIfdId = 26;
        DownsyncSnapshot* srvDownsyncSnapshot = google::protobuf::Arena::Create<DownsyncSnapshot>(theAllocator);
        srvDownsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            InputFrameDownsync* ifdBatch = srvDownsyncSnapshot->add_ifd_batch();
            ifdBatch->add_input_list(getSelfCmdByIfdId(testCmds1, ifdId));
            ifdBatch->add_input_list(32);
        }
        incomingDownsyncSnapshots21[receivedTimerRdfId] = srvDownsyncSnapshot;
    }
}

void initTest22Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto* startRdf = mockAimingRayTestRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));

    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    auto triggerConfigFromTiled1 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled1->set_id(startRdf->triggers(0).id());
    triggerConfigFromTiled1->set_trt(startRdf->triggers(0).trt());
    triggerConfigFromTiled1->set_box_half_size_x(5.f);
    //triggerConfigFromTiled1->set_box_half_size_x(200.f);
    triggerConfigFromTiled1->set_box_half_size_y(200.f);
}

void initTest23Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto bulletCollisionTestStartRdf = mockBulletCollisionTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(bulletCollisionTestStartRdf);

    {
        int receivedEdIfdId = 2;
        int receivedStIfdId = 0;
        int receivedTimerRdfId = globalPrimitiveConsts->starting_render_frame_id()+2;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs23Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 6;
        int receivedStIfdId = 2;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)-1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs23Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 17;
        int receivedStIfdId = 6;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId)-1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs23Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 33;
        int receivedStIfdId = 17;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        incomingUpsyncSnapshotReqs23Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 48;
        int receivedStIfdId = 33;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs23Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 60;
        int receivedStIfdId = 48;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs23Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 128;
        int receivedStIfdId = 60;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs23Intime[receivedTimerRdfId] = req;
    }
/////////////////////////////////////////////////////////////////////////////////////////
    {
        int receivedTimerRdfId = 240;
        int receivedEdIfdId = 6;
        int receivedStIfdId = 2;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs23Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 280;
        int receivedEdIfdId = 2;
        int receivedStIfdId = 0;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs23Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 320;
        int receivedEdIfdId = 17;
        int receivedStIfdId = 6;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs23Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 360;
        int receivedEdIfdId = 128;
        int receivedStIfdId = 60;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs23Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 400;
        int receivedEdIfdId = 33;
        int receivedStIfdId = 17;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        incomingUpsyncSnapshotReqs23Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 420;
        int receivedEdIfdId = 60;
        int receivedStIfdId = 48;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs23Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 480;
        int receivedEdIfdId = 48;
        int receivedStIfdId = 33;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs23Rollback[receivedTimerRdfId] = req;
    }
    {
        int receivedTimerRdfId = 640;
        int receivedEdIfdId = BaseBattle::ConvertToDelayedInputFrameId(1024-1)+1;
        int receivedStIfdId = 128;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs23Rollback[receivedTimerRdfId] = req;
    }
}

void initTest24Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto pistolMagazineTestStartRdf = mockPistolMagazineTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(pistolMagazineTestStartRdf);
}

void initTest25Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockConveyorBeltTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    auto trapConfigFromTiled1 = initializerMapData->add_trap_config_from_tile_list();
    Vec3 initVel1(+1.5f * globalPrimitiveConsts->battle_dynamics_fps(), 0, 0);
    trapConfigFromTiled1->set_id(startRdf->dynamic_traps(0).id());
    trapConfigFromTiled1->set_tpt(startRdf->dynamic_traps(0).tpt());
    trapConfigFromTiled1->set_linear_speed(initVel1.Length());
    trapConfigFromTiled1->set_box_half_size_x(256.f);
    trapConfigFromTiled1->set_box_half_size_y(64.f);
    trapConfigFromTiled1->set_init_q_x(0);
    trapConfigFromTiled1->set_init_q_y(0);
    trapConfigFromTiled1->set_init_q_z(0);
    trapConfigFromTiled1->set_init_q_w(1);

    trapConfigFromTiled1->set_init_linear_vel_x(initVel1.GetX());
    trapConfigFromTiled1->set_init_linear_vel_y(initVel1.GetY());
    trapConfigFromTiled1->set_init_linear_vel_z(initVel1.GetZ());
    
    trapConfigFromTiled1->set_init_x(0);
    trapConfigFromTiled1->set_init_y(256);
    trapConfigFromTiled1->set_init_z(0);

    auto trapConfigFromTiled2 = initializerMapData->add_trap_config_from_tile_list();
    Vec3 initAngVel2(0, JPH_PI*0.25f, 0);
    Vec3 initHingeAxis = initAngVel2.Normalized();
    trapConfigFromTiled2->set_id(startRdf->dynamic_traps(1).id());
    trapConfigFromTiled2->set_tpt(startRdf->dynamic_traps(1).tpt());
    trapConfigFromTiled2->set_box_half_size_x(64.f);
    trapConfigFromTiled2->set_box_half_size_y(8.f);
    trapConfigFromTiled2->set_init_q_x(0);
    trapConfigFromTiled2->set_init_q_y(0);
    trapConfigFromTiled2->set_init_q_z(0);
    trapConfigFromTiled2->set_init_q_w(1);

    trapConfigFromTiled2->set_init_spin_ang_vel_x(initAngVel2.GetX());
    trapConfigFromTiled2->set_init_spin_ang_vel_y(initAngVel2.GetY());
    trapConfigFromTiled2->set_init_spin_ang_vel_z(initAngVel2.GetZ());


    trapConfigFromTiled2->set_init_x(320);
    trapConfigFromTiled2->set_init_y(512);
    trapConfigFromTiled2->set_init_z(0);

    trapConfigFromTiled2->set_limit_1(0.0f);
    trapConfigFromTiled2->set_limit_2(90.0f);
}

void initTest26Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockCrouchTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    auto trapConfigFromTiled1 = initializerMapData->add_trap_config_from_tile_list();
    Vec3 initVel(3.f * globalPrimitiveConsts->battle_dynamics_fps(), 0, 0);
    trapConfigFromTiled1->set_id(startRdf->dynamic_traps(0).id());
    trapConfigFromTiled1->set_tpt(startRdf->dynamic_traps(0).tpt());
    trapConfigFromTiled1->set_linear_speed(initVel.Length());
    trapConfigFromTiled1->set_box_half_size_x(30.f);
    trapConfigFromTiled1->set_box_half_size_y(12.f);
    trapConfigFromTiled1->set_init_q_x(0);
    trapConfigFromTiled1->set_init_q_y(0);
    trapConfigFromTiled1->set_init_q_z(0);
    trapConfigFromTiled1->set_init_q_w(1);

    trapConfigFromTiled1->set_init_linear_vel_x(initVel.GetX());
    trapConfigFromTiled1->set_init_linear_vel_y(initVel.GetY());
    trapConfigFromTiled1->set_init_linear_vel_z(initVel.GetZ());


    trapConfigFromTiled1->set_init_x(700);
    trapConfigFromTiled1->set_init_y(188);
    trapConfigFromTiled1->set_init_z(0);

    trapConfigFromTiled1->set_cooldown_rdf_count(120);
    trapConfigFromTiled1->set_linear_limit_1(-100.0f);
    trapConfigFromTiled1->set_linear_limit_2(+100.0f);
}

void initTest27Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockBulletHitReactionTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

void initTest28Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockBlackShooterTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

void initTest29Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockBlackThrowerTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

void initTest30Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockDeadBulletLeftShiftTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

void initTest31Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto startRdf = mockNpcSpawnerRdf2(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));

    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    auto triggerConfigFromTiled1 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled1->set_id(startRdf->triggers(0).id());
    triggerConfigFromTiled1->set_trt(startRdf->triggers(0).trt());
    triggerConfigFromTiled1->set_box_half_size_x(200.f);
    triggerConfigFromTiled1->set_box_half_size_y(50.f);
    triggerConfigFromTiled1->set_quota(3);
    triggerConfigFromTiled1->set_publishing_to_trigger_id_upon_exhausted(startRdf->triggers(2).id());
    triggerConfigFromTiled1->set_recovery_frames(1);

    auto triggerConfigFromTiled2 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled2->set_id(startRdf->triggers(1).id());
    triggerConfigFromTiled2->set_trt(startRdf->triggers(1).trt());
    triggerConfigFromTiled2->set_delayed_frames((globalPrimitiveConsts->battle_dynamics_fps() >> 1));
    triggerConfigFromTiled2->set_recovery_frames(5*globalPrimitiveConsts->battle_dynamics_fps()); 
    triggerConfigFromTiled2->set_bullet_team_id(3);
    triggerConfigFromTiled2->set_sub_cycle_trigger_frames(20);
    triggerConfigFromTiled2->set_init_q_x(0);
    triggerConfigFromTiled2->set_init_q_y(1);
    triggerConfigFromTiled2->set_init_q_z(0);
    triggerConfigFromTiled2->set_init_q_w(0);
    triggerConfigFromTiled2->set_new_revival_x(startRdf->triggers(1).x());
    triggerConfigFromTiled2->set_new_revival_y(startRdf->triggers(1).y());
    triggerConfigFromTiled2->set_publishing_to_trigger_id_upon_exhausted(startRdf->triggers(0).id());

    // Its own quota is 3 and it subscribes to a "trts().by_movement" whose "quota" is also 3, this "indi_wave_npc_spawner" will use all its "characterSpawnerTimeSeq"
    auto* mutableChSpanwerTimeSeq2_1 = triggerConfigFromTiled2->add_character_spawner_time_seq(); 
    mutableChSpanwerTimeSeq2_1->set_cutoff_rdf_id(1);
    mutableChSpanwerTimeSeq2_1->add_species_id_list(chSpecies.blacksaber1_test_with_vision());
    mutableChSpanwerTimeSeq2_1->add_species_id_list(chSpecies.blacksaber1_test_with_vision());

    auto* mutableChSpanwerTimeSeq2_2 = triggerConfigFromTiled2->add_character_spawner_time_seq(); 
    mutableChSpanwerTimeSeq2_2->set_cutoff_rdf_id(2);
    mutableChSpanwerTimeSeq2_2->add_species_id_list(chSpecies.blacksaber1_test_with_vision());
    mutableChSpanwerTimeSeq2_2->add_species_id_list(chSpecies.blacksaber1_test_with_vision());
    mutableChSpanwerTimeSeq2_2->add_species_id_list(chSpecies.blacksaber1_test_with_vision());
    mutableChSpanwerTimeSeq2_2->add_species_id_list(chSpecies.blacksaber1_test_with_vision());

    auto* mutableChSpanwerTimeSeq2_3 = triggerConfigFromTiled2->add_character_spawner_time_seq(); 
    mutableChSpanwerTimeSeq2_3->set_cutoff_rdf_id(3);
    mutableChSpanwerTimeSeq2_3->add_species_id_list(chSpecies.blacksaber1_test_with_vision());

    auto triggerConfigFromTiled3 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled3->set_id(startRdf->triggers(2).id());
    triggerConfigFromTiled3->set_trt(startRdf->triggers(2).trt());
}

void initTest32Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockRigidSpinForceCrouchingTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    auto trapConfigFromTiled1 = initializerMapData->add_trap_config_from_tile_list();
    Vec3 initAngVel1(0, 0, -0.370796325);
    trapConfigFromTiled1->set_id(startRdf->dynamic_traps(0).id());
    trapConfigFromTiled1->set_tpt(startRdf->dynamic_traps(0).tpt());
    trapConfigFromTiled1->set_box_half_size_x(48.f);
    trapConfigFromTiled1->set_box_half_size_y(8.f);
    trapConfigFromTiled1->set_init_q_x(0);
    trapConfigFromTiled1->set_init_q_y(0);
    trapConfigFromTiled1->set_init_q_z(0);
    trapConfigFromTiled1->set_init_q_w(1);

    trapConfigFromTiled1->set_init_spin_ang_vel_x(initAngVel1.GetX());
    trapConfigFromTiled1->set_init_spin_ang_vel_y(initAngVel1.GetY());
    trapConfigFromTiled1->set_init_spin_ang_vel_z(initAngVel1.GetZ());

    trapConfigFromTiled1->set_init_x(0);
    trapConfigFromTiled1->set_init_y(154);
    trapConfigFromTiled1->set_init_z(0);
}

void initTest33Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockRigidSpinForceCrouchingTestStartRdf2(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    auto trapConfigFromTiled1 = initializerMapData->add_trap_config_from_tile_list();
    Vec3 initAngVel1(0, 0, 0.25);
    trapConfigFromTiled1->set_id(startRdf->dynamic_traps(0).id());
    trapConfigFromTiled1->set_tpt(startRdf->dynamic_traps(0).tpt());
    trapConfigFromTiled1->set_box_half_size_x(48.f);
    trapConfigFromTiled1->set_box_half_size_y(8.f);
    trapConfigFromTiled1->set_init_q_x(0);
    trapConfigFromTiled1->set_init_q_y(0);
    trapConfigFromTiled1->set_init_q_z(0);
    trapConfigFromTiled1->set_init_q_w(1);

    trapConfigFromTiled1->set_init_spin_ang_vel_x(initAngVel1.GetX());
    trapConfigFromTiled1->set_init_spin_ang_vel_y(initAngVel1.GetY());
    trapConfigFromTiled1->set_init_spin_ang_vel_z(initAngVel1.GetZ());

    trapConfigFromTiled1->set_init_x(0);
    trapConfigFromTiled1->set_init_y(154);
    trapConfigFromTiled1->set_init_z(0);
}

void initTest34Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockBtnFTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    auto triggerConfigFromTiled1 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled1->set_id(startRdf->triggers(0).id());
    triggerConfigFromTiled1->set_trt(startRdf->triggers(0).trt());
    triggerConfigFromTiled1->set_box_half_size_x(30.f);
    triggerConfigFromTiled1->set_box_half_size_y(50.f);
    triggerConfigFromTiled1->set_quota(2);
    triggerConfigFromTiled1->set_recovery_frames(3 * globalPrimitiveConsts->battle_dynamics_fps());

    auto triggerConfigFromTiled2 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled2->set_id(startRdf->triggers(1).id());
    triggerConfigFromTiled2->set_trt(startRdf->triggers(1).trt());
    triggerConfigFromTiled2->set_delayed_frames((globalPrimitiveConsts->battle_dynamics_fps() >> 1));
    triggerConfigFromTiled2->set_sub_cycle_trigger_frames(20);
    triggerConfigFromTiled2->set_init_q_x(0);
    triggerConfigFromTiled2->set_init_q_y(1);
    triggerConfigFromTiled2->set_init_q_z(0);
    triggerConfigFromTiled2->set_init_q_w(0);
    triggerConfigFromTiled2->set_new_revival_x(startRdf->triggers(1).x());
    triggerConfigFromTiled2->set_new_revival_y(startRdf->triggers(1).y());
    triggerConfigFromTiled2->set_publishing_to_trigger_id_upon_exhausted(startRdf->triggers(0).id());

    auto* mutablePkSpanwerTimeSeq2_1 = triggerConfigFromTiled2->add_pickable_spawner_time_seq();
    mutablePkSpanwerTimeSeq2_1->set_cutoff_rdf_id(1);
    mutablePkSpanwerTimeSeq2_1->add_pickup_type_list(globalPrimitiveConsts->pkts().hp_small());
    mutablePkSpanwerTimeSeq2_1->add_init_op_list(0);

    auto* mutablePkSpanwerTimeSeq2_2 = triggerConfigFromTiled2->add_pickable_spawner_time_seq();
    mutablePkSpanwerTimeSeq2_2->set_cutoff_rdf_id(2);
    mutablePkSpanwerTimeSeq2_2->add_pickup_type_list(globalPrimitiveConsts->pkts().hp_small());
    mutablePkSpanwerTimeSeq2_2->add_init_op_list(0);
    mutablePkSpanwerTimeSeq2_2->add_pickup_type_list(globalPrimitiveConsts->pkts().mp_small());
    mutablePkSpanwerTimeSeq2_2->add_init_op_list(0);

    auto triggerConfigFromTiled3 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled3->set_id(startRdf->triggers(2).id());
    triggerConfigFromTiled3->set_trt(startRdf->triggers(2).trt());
    triggerConfigFromTiled3->set_delayed_frames((globalPrimitiveConsts->battle_dynamics_fps() >> 1));
    triggerConfigFromTiled3->set_sub_cycle_trigger_frames(20);
    triggerConfigFromTiled3->set_init_q_x(0);
    triggerConfigFromTiled3->set_init_q_y(1);
    triggerConfigFromTiled3->set_init_q_z(0);
    triggerConfigFromTiled3->set_init_q_w(0);
    triggerConfigFromTiled3->set_new_revival_x(startRdf->triggers(2).x());
    triggerConfigFromTiled3->set_new_revival_y(startRdf->triggers(2).y());
    triggerConfigFromTiled3->set_publishing_to_trigger_id_upon_exhausted(startRdf->triggers(0).id());

    auto* mutablePkSpanwerTimeSeq3_1 = triggerConfigFromTiled3->add_pickable_spawner_time_seq();
    mutablePkSpanwerTimeSeq3_1->set_cutoff_rdf_id(1);
    mutablePkSpanwerTimeSeq3_1->add_pickup_type_list(globalPrimitiveConsts->pkts().hp_small());
    mutablePkSpanwerTimeSeq3_1->add_init_op_list(3);

    /*
    [Kill drop] The scenario's NPC must drop one pickable when it dies, because that is what the
    "1 dropped from exhausted NPC" expectation at rdf 437 counts. Give its species a battle-scope drop table
    whose only real candidate carries all the weight, so the weighted draw can never resolve to "None".
    */
    auto* speciesDropList = &((*initializerMapData->mutable_battle_specific_config()->mutable_per_species_drop_options_override())[startRdf->npcs(0).chd().species_id()]);
    auto* noneDropEntry = speciesDropList->add_entries();
    noneDropEntry->set_pickup_type(globalPrimitiveConsts->pkts().none());
    noneDropEntry->set_weight(0);
    auto* hpDropEntry = speciesDropList->add_entries();
    hpDropEntry->set_pickup_type(globalPrimitiveConsts->pkts().hp_small());
    hpDropEntry->set_weight(1);
}

RenderFrame* mockAdhocBombStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto* startRdf = TestHelper::NewPreallocatedRdf(1, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());

    auto characterConfigs = globalConfigConsts->character_configs();

    const float playerX = 0.0f;
    const float playerY = 110.0f;

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(playerX);
    playerCh1->set_y(playerY);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    startRdf->set_npc_id_counter(1);
    startRdf->set_npc_count(0);
    startRdf->set_bullet_id_counter(1);

    // The Bomb pickup, right on top of the player so that it is collected immediately.
    // [REMINDER] "TestHelper::NewPreallocatedRdf" preallocates "default_prealloc_pickable_capacity()" slots (each
    // carrying the terminating id), so a test-placed pickable must overwrite slot 0 instead of appending with
    // "add_pickables()" -- exactly like the "mutable_npcs(0)"/"mutable_bullets(0)" usages elsewhere in this file.
    auto pk1 = startRdf->mutable_pickables(0);
    pk1->set_id(1);
    pk1->set_pickup_type(globalPrimitiveConsts->pkts().bomb());
    pk1->set_pk_state(PickableState::PIdle);
    pk1->set_frames_in_pk_state(0);
    pk1->set_x(playerX);
    pk1->set_y(playerY);
    pk1->set_z(0);
    pk1->set_vel_x(0);
    pk1->set_vel_y(0);
    pk1->set_vel_z(0);
    pk1->set_remaining_lifetime_rdf_count(globalPrimitiveConsts->magic_rdf_cnt_infinite());
    pk1->set_remaining_recur_quota(1);
    pk1->set_picker_ud(0);
    startRdf->set_pickable_count(1);
    startRdf->set_pickable_id_counter(2);

    return startRdf;
}

void initTest54Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockAdhocBombStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

RenderFrame* mockSkillTreeStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto* startRdf = TestHelper::NewPreallocatedRdf(1, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());

    auto characterConfigs = globalConfigConsts->character_configs();

    const float playerX = 0.0f;
    const float playerY = 110.0f;

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bladegirl();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(playerX);
    playerCh1->set_y(playerY);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    startRdf->set_npc_id_counter(1);
    startRdf->set_npc_count(0);
    startRdf->set_bullet_id_counter(1);

    return startRdf;
}

RenderFrame* mockHopLandingStartRdf(google::protobuf::Arena* theAllocator, const Skill& hopSkill, const int framesToRecover) {
    /*
    [Hop land-stop] A battle whose only moving part is the player ALREADY committed to a hop attack, so the timeline
    is exact rather than input-dependent: "startup_frames" of wind-up from the authored state, then the hop from
    "self_lock_vel_x/y", then a touchdown that happens while the skill still has recovery left. That last property is
    the whole point -- it is the state the "fallstopping_rdf_countdown" brake exists for.
    */
    auto* startRdf = mockSkillTreeStartRdf(theAllocator);
    // Almost on the floor (which tops out at y=100) so the character is grounded before the active phase: the lift
    // then reads as a hop rather than as the tail of the spawn fall.
    auto playerCh1 = startRdf->mutable_players(0)->mutable_chd();
    playerCh1->set_y(100.5f);
    playerCh1->set_ch_state(hopSkill.bound_ch_state());
    playerCh1->set_frames_in_ch_state(0);
    playerCh1->set_frames_to_recover(framesToRecover);
    playerCh1->set_active_skill_id(hopSkill.id());
    playerCh1->set_active_skill_hit(1);
    return startRdf;
}

void initTest63Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator, const uint64_t seedSkillTreeState) {
    auto startRdf = mockSkillTreeStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    /*
    Seeds "CharacterDownsync.skill_tree_state" through the same channel a story-mode save or a backend ruleset would
    use. Seed 0 is written explicitly, not skipped: the species baseline is 0 and this scenario wants a state it fully
    controls.
    */
    auto* bsc = initializerMapData->mutable_battle_specific_config();
    (*bsc->mutable_character_overrides())[BaseBattleCollisionFilter::calcPlayerUserData(1)].set_skill_tree_state(seedSkillTreeState);
}

void initTest35Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockBtnFTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    auto triggerConfigFromTiled1 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled1->set_id(startRdf->triggers(0).id());
    triggerConfigFromTiled1->set_trt(startRdf->triggers(0).trt());
    triggerConfigFromTiled1->set_box_half_size_x(30.f);
    triggerConfigFromTiled1->set_box_half_size_y(50.f);
    triggerConfigFromTiled1->set_quota(2);
    triggerConfigFromTiled1->set_recovery_frames(3 * globalPrimitiveConsts->battle_dynamics_fps());

    auto triggerConfigFromTiled2 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled2->set_id(startRdf->triggers(1).id());
    triggerConfigFromTiled2->set_trt(startRdf->triggers(1).trt());
    triggerConfigFromTiled2->set_delayed_frames((globalPrimitiveConsts->battle_dynamics_fps() >> 1));
    triggerConfigFromTiled2->set_sub_cycle_trigger_frames(20);
    triggerConfigFromTiled2->set_init_q_x(0);
    triggerConfigFromTiled2->set_init_q_y(1);
    triggerConfigFromTiled2->set_init_q_z(0);
    triggerConfigFromTiled2->set_init_q_w(0);
    triggerConfigFromTiled2->set_new_revival_x(startRdf->triggers(1).x());
    triggerConfigFromTiled2->set_new_revival_y(startRdf->triggers(1).y());
    triggerConfigFromTiled2->set_publishing_to_trigger_id_upon_exhausted(startRdf->triggers(0).id());

    auto* mutablePkSpanwerTimeSeq2_1 = triggerConfigFromTiled2->add_pickable_spawner_time_seq();
    mutablePkSpanwerTimeSeq2_1->set_cutoff_rdf_id(1);
    mutablePkSpanwerTimeSeq2_1->add_pickup_type_list(globalPrimitiveConsts->pkts().hp_small());
    mutablePkSpanwerTimeSeq2_1->add_init_op_list(3);

    auto* mutablePkSpanwerTimeSeq2_2 = triggerConfigFromTiled2->add_pickable_spawner_time_seq();
    mutablePkSpanwerTimeSeq2_2->set_cutoff_rdf_id(2);
    mutablePkSpanwerTimeSeq2_2->add_pickup_type_list(globalPrimitiveConsts->pkts().hp_small());
    mutablePkSpanwerTimeSeq2_2->add_init_op_list(0);
    mutablePkSpanwerTimeSeq2_2->add_pickup_type_list(globalPrimitiveConsts->pkts().mp_small());
    mutablePkSpanwerTimeSeq2_2->add_init_op_list(0);

    auto triggerConfigFromTiled3 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled3->set_id(startRdf->triggers(2).id());
    triggerConfigFromTiled3->set_trt(startRdf->triggers(2).trt());
    triggerConfigFromTiled3->set_delayed_frames((globalPrimitiveConsts->battle_dynamics_fps() >> 1));
    triggerConfigFromTiled3->set_sub_cycle_trigger_frames(20);
    triggerConfigFromTiled3->set_init_q_x(0);
    triggerConfigFromTiled3->set_init_q_y(1);
    triggerConfigFromTiled3->set_init_q_z(0);
    triggerConfigFromTiled3->set_init_q_w(0);
    triggerConfigFromTiled3->set_new_revival_x(startRdf->triggers(2).x());
    triggerConfigFromTiled3->set_new_revival_y(startRdf->triggers(2).y());
    triggerConfigFromTiled3->set_publishing_to_trigger_id_upon_exhausted(startRdf->triggers(0).id());

    auto* mutablePkSpanwerTimeSeq3_1 = triggerConfigFromTiled3->add_pickable_spawner_time_seq();
    mutablePkSpanwerTimeSeq3_1->set_cutoff_rdf_id(1);
    mutablePkSpanwerTimeSeq3_1->add_pickup_type_list(globalPrimitiveConsts->pkts().hp_small());
    mutablePkSpanwerTimeSeq3_1->add_init_op_list(4);
}

void initTest36Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockTriggerTrapInteractionTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    auto triggerConfigFromTiled1 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled1->set_id(startRdf->triggers(0).id());
    triggerConfigFromTiled1->set_trt(startRdf->triggers(0).trt());
    triggerConfigFromTiled1->set_delayed_frames((globalPrimitiveConsts->battle_dynamics_fps() >> 1));
    triggerConfigFromTiled1->set_sub_cycle_trigger_frames(20);
    triggerConfigFromTiled1->set_init_q_x(0);
    triggerConfigFromTiled1->set_init_q_y(0);
    triggerConfigFromTiled1->set_init_q_z(0);
    triggerConfigFromTiled1->set_init_q_w(1);
    triggerConfigFromTiled1->set_quota(12);
    triggerConfigFromTiled1->set_box_half_size_x(30.0f);
    triggerConfigFromTiled1->set_box_half_size_y(50.0f);
    triggerConfigFromTiled1->set_recovery_frames(120);
    triggerConfigFromTiled1->set_new_revival_x(startRdf->triggers(0).x());
    triggerConfigFromTiled1->set_new_revival_y(startRdf->triggers(0).y());

    auto trapConfigFromTiled1 = initializerMapData->add_trap_config_from_tile_list();
    Vec3 initAngVel1(0, JPH_PI*0.25f, 0);
    Vec3 initHingeAxis = initAngVel1.Normalized();
    trapConfigFromTiled1->set_id(startRdf->dynamic_traps(0).id());
    trapConfigFromTiled1->set_tpt(startRdf->dynamic_traps(0).tpt());
    trapConfigFromTiled1->set_box_half_size_x(6.f);
    trapConfigFromTiled1->set_box_half_size_y(8.f);
    trapConfigFromTiled1->set_init_q_x(0);
    trapConfigFromTiled1->set_init_q_y(0);
    trapConfigFromTiled1->set_init_q_z(0);
    trapConfigFromTiled1->set_init_q_w(1);

    trapConfigFromTiled1->set_init_spin_ang_vel_x(initAngVel1.GetX());
    trapConfigFromTiled1->set_init_spin_ang_vel_y(initAngVel1.GetY());
    trapConfigFromTiled1->set_init_spin_ang_vel_z(initAngVel1.GetZ());


    trapConfigFromTiled1->set_init_x(128);
    trapConfigFromTiled1->set_init_y(1024);
    trapConfigFromTiled1->set_init_z(0);

    trapConfigFromTiled1->set_limit_1(0.0f);
    trapConfigFromTiled1->set_limit_2(90.0f);

    trapConfigFromTiled1->set_subscribes_to_trigger_id(startRdf->triggers(0).id());
}

void initTest37Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockDef1Rdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    {
        int receivedEdIfdId = 2;
        int receivedStIfdId = 0;
        int receivedTimerRdfId = globalPrimitiveConsts->starting_render_frame_id() + 2;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs37Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 6;
        int receivedStIfdId = 2;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs37Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 17;
        int receivedStIfdId = 6;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs37Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 33;
        int receivedStIfdId = 17;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        incomingUpsyncSnapshotReqs37Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 48;
        int receivedStIfdId = 33;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        incomingUpsyncSnapshotReqs37Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 58;
        int receivedStIfdId = 48;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs37Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 59;
        int receivedStIfdId = 58;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        incomingUpsyncSnapshotReqs37Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 69;
        int receivedStIfdId = 59;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs37Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 71;
        int receivedStIfdId = 69;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        incomingUpsyncSnapshotReqs37Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 128;
        int receivedStIfdId = 71;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs37Intime[receivedTimerRdfId] = req;
    }
}

void initTest76Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockDef1Rdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    {
        int receivedEdIfdId = 2;
        int receivedStIfdId = 0;
        int receivedTimerRdfId = globalPrimitiveConsts->starting_render_frame_id() + 2;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs76Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 6;
        int receivedStIfdId = 2;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs76Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 17;
        int receivedStIfdId = 6;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs76Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 33;
        int receivedStIfdId = 17;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        incomingUpsyncSnapshotReqs76Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 48;
        int receivedStIfdId = 33;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        incomingUpsyncSnapshotReqs76Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 58;
        int receivedStIfdId = 48;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs76Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 59;
        int receivedStIfdId = 58;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        incomingUpsyncSnapshotReqs76Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 69;
        int receivedStIfdId = 59;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs76Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 71;
        int receivedStIfdId = 69;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(32);
        }
        incomingUpsyncSnapshotReqs76Intime[receivedTimerRdfId] = req;
    }
    {
        int receivedEdIfdId = 128;
        int receivedStIfdId = 71;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs76Intime[receivedTimerRdfId] = req;
    }
}

void initTest38Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockBat1TestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

void initTest39Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    // See digram(s) in "JoltDLLMU/StairsMechanismProposal".
    auto startRdf = mockStairsStartRdf(theAllocator);
    std::vector<bool> slipJumpOptions(hulls.size(), false);
    slipJumpOptions[2] = true;

    std::vector<bool> boxOptions(hulls.size(), true);
    boxOptions[4] = false;

    std::vector<JPH::Quat> boxQs(hulls.size(), JPH::Quat::sIdentity());

    std::vector<bool> stairsPOptions(hulls.size(), false);
    stairsPOptions[4] = true;

    std::vector<bool> stairsNOptions(hulls.size(), false);
    stairsNOptions[3] = true;

    TestHelper::AddHullsToWsReq(initializerMapData, hulls, boxOptions, boxQs, slipJumpOptions, stairsPOptions, stairsNOptions);
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

void initTest40Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    // See digram(s) in "JoltDLLMU/StairsMechanismProposal".
    auto startRdf = mockRegularSlopeStartRdf(theAllocator);
    std::vector<bool> slipJumpOptions(hulls.size(), false);

    std::vector<bool> boxOptions(hulls.size(), true);
    boxOptions[2] = false;
    boxOptions[4] = false;

    std::vector<JPH::Quat> boxQs(hulls.size(), JPH::Quat::sIdentity());

    std::vector<bool> stairsPOptions(hulls.size(), false);
    stairsPOptions[4] = true;

    std::vector<bool> stairsNOptions(hulls.size(), false);

    TestHelper::AddHullsToWsReq(initializerMapData, hulls, boxOptions, boxQs, slipJumpOptions, stairsPOptions, stairsNOptions);
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

void initTest41Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockBossRoomStartRdf(theAllocator);
    std::vector<bool> slipJumpOptions(hulls.size(), false);

    std::vector<bool> boxOptions(hulls.size(), true);
    std::vector<JPH::Quat> boxQs(hulls.size(), JPH::Quat::sIdentity());
    std::vector<bool> stairsPOptions(hulls.size(), false);
    std::vector<bool> stairsNOptions(hulls.size(), false);

    TestHelper::AddHullsToWsReq(initializerMapData, hulls, boxOptions, boxQs, slipJumpOptions, stairsPOptions, stairsNOptions);
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    //////////////////////////////////////////////////////////////////////////////////////////////////////////
    auto trapConfigFromTiled1 = initializerMapData->add_trap_config_from_tile_list();
    trapConfigFromTiled1->set_id(startRdf->dynamic_traps(0).id());
    trapConfigFromTiled1->set_tpt(startRdf->dynamic_traps(0).tpt());
    trapConfigFromTiled1->set_box_half_size_x(10.f);
    trapConfigFromTiled1->set_box_half_size_y(256.f);
    trapConfigFromTiled1->set_init_q_x(0);
    trapConfigFromTiled1->set_init_q_y(0);
    trapConfigFromTiled1->set_init_q_z(0);
    trapConfigFromTiled1->set_init_q_w(1);
    trapConfigFromTiled1->set_quota(1);
    trapConfigFromTiled1->set_init_not_moving(true);
    trapConfigFromTiled1->set_subscribes_to_trigger_id(startRdf->triggers(2).id());

    trapConfigFromTiled1->set_init_x(startRdf->dynamic_traps(0).x());
    trapConfigFromTiled1->set_init_y(startRdf->dynamic_traps(0).y());
    trapConfigFromTiled1->set_init_z(0);

    auto trapConfigFromTiled2 = initializerMapData->add_trap_config_from_tile_list();
    trapConfigFromTiled2->set_id(startRdf->dynamic_traps(1).id());
    trapConfigFromTiled2->set_tpt(startRdf->dynamic_traps(1).tpt());
    trapConfigFromTiled2->set_box_half_size_x(10.f);
    trapConfigFromTiled2->set_box_half_size_y(32.f);
    trapConfigFromTiled2->set_init_q_x(0);
    trapConfigFromTiled2->set_init_q_y(0);
    trapConfigFromTiled2->set_init_q_z(0);
    trapConfigFromTiled2->set_init_q_w(1);
    trapConfigFromTiled2->set_quota(1);
    trapConfigFromTiled2->set_init_not_moving(true);
    trapConfigFromTiled2->set_subscribes_to_trigger_id(startRdf->triggers(3).id());

    trapConfigFromTiled2->set_init_x(startRdf->dynamic_traps(1).x());
    trapConfigFromTiled2->set_init_y(startRdf->dynamic_traps(1).y());
    trapConfigFromTiled2->set_init_z(0);

    //////////////////////////////////////////////////////////////////////////////////////////////////////////
    auto triggerConfigFromTiled1 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled1->set_id(startRdf->triggers(0).id());
    triggerConfigFromTiled1->set_trt(startRdf->triggers(0).trt());
    triggerConfigFromTiled1->set_box_half_size_x(10.f);
    triggerConfigFromTiled1->set_box_half_size_y(32.f);
    triggerConfigFromTiled1->set_init_q_x(0);
    triggerConfigFromTiled1->set_init_q_y(0);
    triggerConfigFromTiled1->set_init_q_z(0);
    triggerConfigFromTiled1->set_init_q_w(1);
    triggerConfigFromTiled1->set_quota(1);
    triggerConfigFromTiled1->set_publishing_to_trigger_id_upon_exhausted(startRdf->triggers(2).id());

    auto triggerConfigFromTiled2 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled2->set_id(startRdf->triggers(1).id());
    triggerConfigFromTiled2->set_trt(startRdf->triggers(1).trt());
    triggerConfigFromTiled2->set_box_half_size_x(10.f);
    triggerConfigFromTiled2->set_box_half_size_y(32.f);
    triggerConfigFromTiled2->set_init_q_x(0);
    triggerConfigFromTiled2->set_init_q_y(0);
    triggerConfigFromTiled2->set_init_q_z(0);
    triggerConfigFromTiled2->set_init_q_w(1);
    triggerConfigFromTiled2->set_quota(1);
    triggerConfigFromTiled2->set_publishing_to_trigger_id_upon_exhausted(startRdf->triggers(2).id());

    auto triggerConfigFromTiled3 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled3->set_id(startRdf->triggers(2).id());
    triggerConfigFromTiled3->set_trt(startRdf->triggers(2).trt());
    triggerConfigFromTiled3->set_box_half_size_x(5.f);
    triggerConfigFromTiled3->set_box_half_size_y(5.f);
    triggerConfigFromTiled3->set_init_q_x(0);
    triggerConfigFromTiled3->set_init_q_y(0);
    triggerConfigFromTiled3->set_init_q_z(0);
    triggerConfigFromTiled3->set_init_q_w(1);
    triggerConfigFromTiled3->set_recovery_frames(1);
    triggerConfigFromTiled3->set_quota(globalPrimitiveConsts->magic_quota_infinite());

    auto triggerConfigFromTiled4 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled4->set_id(startRdf->triggers(3).id());
    triggerConfigFromTiled4->set_trt(startRdf->triggers(3).trt());
    triggerConfigFromTiled4->set_box_half_size_x(5.f);
    triggerConfigFromTiled4->set_box_half_size_y(5.f);
    triggerConfigFromTiled4->set_init_q_x(0);
    triggerConfigFromTiled4->set_init_q_y(0);
    triggerConfigFromTiled4->set_init_q_z(0);
    triggerConfigFromTiled4->set_init_q_w(1);
    triggerConfigFromTiled4->set_quota(1);
    triggerConfigFromTiled4->set_publishing_to_trigger_id_upon_exhausted(startRdf->triggers(2).id());

    auto triggerConfigFromTiled5 = initializerMapData->add_trigger_config_from_tile_list();
    triggerConfigFromTiled5->set_id(startRdf->triggers(4).id());
    triggerConfigFromTiled5->set_trt(startRdf->triggers(4).trt());
    triggerConfigFromTiled5->set_box_half_size_x(10.f);
    triggerConfigFromTiled5->set_box_half_size_y(256.f);
    triggerConfigFromTiled5->set_init_q_x(0);
    triggerConfigFromTiled5->set_init_q_y(0);
    triggerConfigFromTiled5->set_init_q_z(0);
    triggerConfigFromTiled5->set_init_q_w(1);
    triggerConfigFromTiled5->set_quota(1);
}

void initTest42Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockBladeGirlSkillRdf2(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

void initTest43Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockSpringTrapTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    //////////////////////////////////////////////////////////////////////////////////////////////////////////
    auto trapConfigFromTiled1 = initializerMapData->add_trap_config_from_tile_list();
    trapConfigFromTiled1->set_id(startRdf->dynamic_traps(0).id());
    trapConfigFromTiled1->set_tpt(startRdf->dynamic_traps(0).tpt());
    trapConfigFromTiled1->set_box_half_size_x(16.f);
    trapConfigFromTiled1->set_box_half_size_y(8.f);
    trapConfigFromTiled1->set_init_x(startRdf->dynamic_traps(0).x());
    trapConfigFromTiled1->set_init_y(startRdf->dynamic_traps(0).y());
    trapConfigFromTiled1->set_init_q_x(0);
    trapConfigFromTiled1->set_init_q_y(0);
    trapConfigFromTiled1->set_init_q_z(0);
    trapConfigFromTiled1->set_init_q_w(1);
    trapConfigFromTiled1->set_limit_1(-2.0f);
    trapConfigFromTiled1->set_limit_2(+6.0f);
    trapConfigFromTiled1->set_limit_3(4.0f *globalPrimitiveConsts->battle_dynamics_fps() * globalPrimitiveConsts->battle_dynamics_fps());
    trapConfigFromTiled1->set_limit_4(0.01f);
    trapConfigFromTiled1->set_init_linear_vel_y(+1.0f);
    trapConfigFromTiled1->set_init_not_moving(true);

    auto trapConfigFromTiled2 = initializerMapData->add_trap_config_from_tile_list();
    trapConfigFromTiled2->set_id(startRdf->dynamic_traps(1).id());
    trapConfigFromTiled2->set_tpt(startRdf->dynamic_traps(1).tpt());
    trapConfigFromTiled2->set_hp(14);
    trapConfigFromTiled2->set_box_half_size_x(16.f);
    trapConfigFromTiled2->set_box_half_size_y(16.f);
    trapConfigFromTiled2->set_init_x(startRdf->dynamic_traps(1).x());
    trapConfigFromTiled2->set_init_y(startRdf->dynamic_traps(1).y());
    trapConfigFromTiled2->set_init_q_x(0);
    trapConfigFromTiled2->set_init_q_y(0);
    trapConfigFromTiled2->set_init_q_z(0);
    trapConfigFromTiled2->set_init_q_w(1);
}

void initTest44Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockTerrainSpikeStartRdf(theAllocator);
    std::vector<bool> slipJumpOptions(hulls.size(), false);
    slipJumpOptions[3] = true;

    std::vector<bool> boxOptions(hulls.size(), true);

    std::vector<JPH::Quat> boxQs(hulls.size(), JPH::Quat::sIdentity());

    std::vector<bool> stairsPOptions(hulls.size(), false);

    std::vector<bool> stairsNOptions(hulls.size(), false);

    std::vector<float> providesDamages(hulls.size(), 0.0f);
    providesDamages[1] = 10.0f;

    TestHelper::AddHullsToWsReq(initializerMapData, hulls, boxOptions, boxQs, slipJumpOptions, stairsPOptions, stairsNOptions, providesDamages);
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    auto trapConfigFromTiled1 = initializerMapData->add_trap_config_from_tile_list();
    Vec3 initVel(0.5f * globalPrimitiveConsts->battle_dynamics_fps(), 0, 0);
    trapConfigFromTiled1->set_id(startRdf->dynamic_traps(0).id());
    trapConfigFromTiled1->set_tpt(startRdf->dynamic_traps(0).tpt());
    trapConfigFromTiled1->set_linear_speed(initVel.Length());
    trapConfigFromTiled1->set_box_half_size_x(30.f);
    trapConfigFromTiled1->set_box_half_size_y(12.f);
    trapConfigFromTiled1->set_init_q_x(0);
    trapConfigFromTiled1->set_init_q_y(0);
    trapConfigFromTiled1->set_init_q_z(0);
    trapConfigFromTiled1->set_init_q_w(1);

    trapConfigFromTiled1->set_init_linear_vel_x(initVel.GetX());
    trapConfigFromTiled1->set_init_linear_vel_y(initVel.GetY());
    trapConfigFromTiled1->set_init_linear_vel_z(initVel.GetZ());


    trapConfigFromTiled1->set_init_x(100);
    trapConfigFromTiled1->set_init_y(130);
    trapConfigFromTiled1->set_init_z(0);

    trapConfigFromTiled1->set_friction(0.09f / globalPrimitiveConsts->default_ch_friction());
    trapConfigFromTiled1->set_cooldown_rdf_count(120);
    trapConfigFromTiled1->set_linear_limit_1(-30.0f);
    trapConfigFromTiled1->set_linear_limit_2(+30.0f);

    {
        auto* barrierAttr = trapConfigFromTiled1->mutable_barrier_attr();
        barrierAttr->set_provides_damage(1.0f);

        {
            auto* damageProvidingSection = trapConfigFromTiled1->add_damage_providing_sections();
            damageProvidingSection->set_is_box(true);
            damageProvidingSection->set_box_q_x(0);
            damageProvidingSection->set_box_q_y(0);
            damageProvidingSection->set_box_q_z(0);
            damageProvidingSection->set_box_q_w(1);
            
            auto* p1 = damageProvidingSection->add_points();
            p1->set_x(+trapConfigFromTiled1->box_half_size_x() - 3.f);
            p1->set_y(+trapConfigFromTiled1->box_half_size_y());

            auto* p2 = damageProvidingSection->add_points();
            p2->set_x(+trapConfigFromTiled1->box_half_size_x() - 3.f);
            p2->set_y(+trapConfigFromTiled1->box_half_size_y() + 5.f);

            auto* p3 = damageProvidingSection->add_points();
            p3->set_x(-trapConfigFromTiled1->box_half_size_x() + 3.f);
            p3->set_y(+trapConfigFromTiled1->box_half_size_y() + 5.f);

            auto* p4 = damageProvidingSection->add_points();
            p4->set_x(-trapConfigFromTiled1->box_half_size_x() + 3.f);
            p4->set_y(+trapConfigFromTiled1->box_half_size_y());
        }
        {
            auto* collidingSectionOverride = trapConfigFromTiled1->mutable_colliding_section_override();
            collidingSectionOverride->set_is_box(true);
            collidingSectionOverride->set_box_q_x(0);
            collidingSectionOverride->set_box_q_y(0);
            collidingSectionOverride->set_box_q_z(0);
            collidingSectionOverride->set_box_q_w(1);
            
            auto* p1 = collidingSectionOverride->add_points();
            p1->set_x(+trapConfigFromTiled1->box_half_size_x());
            p1->set_y(+trapConfigFromTiled1->box_half_size_y());

            auto* p2 = collidingSectionOverride->add_points();
            p2->set_x(+trapConfigFromTiled1->box_half_size_x());
            p2->set_y(-trapConfigFromTiled1->box_half_size_y());

            auto* p3 = collidingSectionOverride->add_points();
            p3->set_x(-trapConfigFromTiled1->box_half_size_x());
            p3->set_y(-trapConfigFromTiled1->box_half_size_y());

            auto* p4 = collidingSectionOverride->add_points();
            p4->set_x(-trapConfigFromTiled1->box_half_size_x());
            p4->set_y(+trapConfigFromTiled1->box_half_size_y());
        }
    }
}

std::string outStr;
std::string player1OutStr, player2OutStr;
std::string referencePlayer1OutStr, referencePlayer2OutStr;
std::map<int, uint64_t> testCmds45 = {
    {0, 0},
    {119, 0},
    {120, 32},
    {121, 0},
};

std::unordered_map<int, WsReq*> incomingUpsyncSnapshotReqs45Intime;

RenderFrame* mockRedRidinghoodAirDampingRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.red_ridinghood();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-85);
    playerCh1->set_y(200);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto playerCh2 = player2->mutable_chd();
    auto playerCh2Species = chSpecies.bladegirl();
    auto cc2 = characterConfigs[playerCh2Species];
    playerCh2->set_x(+90);
    playerCh2->set_y(200);
    playerCh2->set_speed(cc2.speed());
    playerCh2->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh2->set_frames_to_recover(0);
    playerCh2->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh2->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh2->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh2->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh2->set_aiming_q_x(0);
    playerCh2->set_aiming_q_y(0);
    playerCh2->set_aiming_q_z(0);
    playerCh2->set_aiming_q_w(1);
    playerCh2->set_vel_x(0);
    playerCh2->set_vel_y(0);
    playerCh2->set_hp(cc2.hp());
    playerCh2->set_species_id(playerCh2Species);
    playerCh2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());
    player2->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player2->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player2->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player2->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

RenderFrame* mockWolverine1SummonAiStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    /*
    Player: BountyHunter, facing -x towards the NPC. He is the ONLY damage source in this test -- a single ground pistol shot (HunterPistolId -> BasicPistolBulletGround, damage 10).
    */
    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-5);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(cTurnbackAroundYAxis.GetX());
    playerCh1->set_q_y(cTurnbackAroundYAxis.GetY());
    playerCh1->set_q_z(cTurnbackAroundYAxis.GetZ());
    playerCh1->set_q_w(cTurnbackAroundYAxis.GetW());
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(cTurnbackAroundYAxis.GetX());
    player1->set_revival_q_y(cTurnbackAroundYAxis.GetY());
    player1->set_revival_q_z(cTurnbackAroundYAxis.GetZ());
    player1->set_revival_q_w(cTurnbackAroundYAxis.GetW());

    /*
    NPC: Wolverine1 at the SAME spot as "TestCase46" (x = -70, i.e. 18 world units of clearance from the left pillar at x = -100), facing +x towards the player so that his backwards retreat heads into that pillar.

    "npcHpSlightlyAbove10Pct" is deliberately ABOVE "hp/10" so that his AI must NOT summon yet; the single pistol shot below brings him under the threshold.
    */
    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NIdle); // Stays put, so the retreat geometry is exactly as designed.
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.wolverine1();
    auto npcCc1 = characterConfigs[npcCh1Species];
    const int npcHpSlightlyAbove10Pct = (npcCc1.hp() / 10) + 4;
    npcCh1->set_x(-70);
    npcCh1->set_y(100);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(0);
    npcCh1->set_q_y(0);
    npcCh1->set_q_z(0);
    npcCh1->set_q_w(1);
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcHpSlightlyAbove10Pct);
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(2);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

void initTest47Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockWolverine1SummonAiStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

bool runTestCase47(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    [TESTCASE] the AI decision path of "Wolverine1Summon1Id", i.e. "Wolverine1NpcReaction" returning "TARGET_CH_REACTION_USE_SLOT_C" only below 10% HP.

    Unlike "TestCase46" (which drives the very same skill through the player's "btn_c"), here EVERY self input is zero except ONE "btn_b" from the BountyHunter player. The summon can therefore only be triggered by the NPC's own reaction, and it must happen strictly AFTER that shot has taken him under the 10% threshold.
    */
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest47Data(initializerMapData, hulls, theAllocator);

    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    // Locate "Wolverine1Summon1Id" from config instead of hardcoding the id.
    uint32_t summonSkillId = 0;
    const Skill* summonSkill = nullptr;
    for (auto& [candSkillId, candSkill] : globalConfigConsts->skill_configs()) {
        if (2 <= candSkill.hits_size() && globalPrimitiveConsts->ch_species().none() != candSkill.hits(1).summonee_species_id()) {
            summonSkillId = candSkillId;
            summonSkill = &candSkill;
            break;
        }
    }
    if (nullptr == summonSkill) {
        std::cerr << "TestCase47/No skill owns a 'summonee_species_id' in its 2nd hit, is 'PbSkills.WolverineSummon1' missing?" << std::endl;
        exit(1);
    }
    const uint32_t summoneeSpeciesId = summonSkill->hits(1).summonee_species_id();
    const int expectedSpawnCnt = 3; // one summoned NPC per carrier hit (hits 1..3)
    JPH_ASSERT(globalPrimitiveConsts->ch_species().none() != summoneeSpeciesId);
    JPH_ASSERT(4 == summonSkill->hits_size());

    const auto& chSpecies = globalPrimitiveConsts->ch_species();
    /*
    [WARNING] Deliberately NOT using "character_configs().at(...)" here. A protobuf "Map::at/count" issued from this (test) translation unit disagrees with the very same map when iterated here, and with lookups done inside "joltc.dll" (e.g. "BaseBattle::getCc"), hence only ITERATION is reliable from the test binary.
    */
    const CharacterConfig* npcCcPtr = nullptr;
    for (auto& kv : globalConfigConsts->character_configs()) {
        if (kv.first == chSpecies.wolverine1()) {
            npcCcPtr = &(kv.second);
            break;
        }
    }
    if (nullptr == npcCcPtr) {
        std::cerr << "TestCase47/No character config for Wolverine1" << std::endl;
        exit(1);
    }
    const CharacterConfig& npcCc = *npcCcPtr;
    const uint32_t startNpcId = 1;
    const uint64_t startNpcUd = APP_CalcNpcUserData(startNpcId);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int shootRdfId = outerTimerRdfId + 10;
    const int loopRdfCnt = shootRdfId + 300;

    int newChaserRdfId = 0;
    const uint64_t btnBCmd = APP_EncodeInput(0, 0, 0, 1, 0, 0, 0, 0, 0, 0);

    int hpAtShoot = 0, hpAfterHit = 0, hitRdfId = 0;
    int gaugeQuotaAtShoot = -1;
    int firstWindupRdfId = 0;
    int summonRdfId = 0;
    int firstSummonRdfId = 0;
    int gaugeQuotaAtSummon = -1;
    int npcCntAtEnd = -1;
    int hpAtEnd = -1;
    std::vector<uint32_t> spawnedSpecies;

    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = 0;
        if (shootRdfId == outerTimerRdfId) {
            inSingleInput = btnBCmd;
        }
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase47/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << std::endl;
            exit(1);
        }
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        JPH_ASSERT(0 < outerTimerRdf->npc_count());
        const auto& npcChd = outerTimerRdf->npcs(0).chd();

        if (shootRdfId == outerTimerRdfId) {
            hpAtShoot = npcChd.hp();
            gaugeQuotaAtShoot = npcChd.super_atk_gauge().quota();
        }

        // The single pistol shot must drop him below 10% HP.
        if (0 == hitRdfId && 0 < hpAtShoot && npcChd.hp() < hpAtShoot) {
            hitRdfId = outerTimerRdfId;
            hpAfterHit = npcChd.hp();
        }

        // The windup bullet, i.e. the AI's cast.
        if (0 == firstWindupRdfId) {
            for (int i = 0; i < outerTimerRdf->bullet_count(); i++) {
                const auto& candBl = outerTimerRdf->bullets(i);
                if (globalPrimitiveConsts->terminating_bullet_id() == candBl.id()) break;
                if (summonSkillId != candBl.skill_id() || 1 != candBl.active_skill_hit()) continue;
                firstWindupRdfId = outerTimerRdfId;
                // [REMINDER] The caster must be the NPC, not the player and not a trigger.
                JPH_ASSERT(startNpcUd == candBl.offender_ud());
                break;
            }
        }

        if (0 == firstSummonRdfId && 2 <= outerTimerRdf->npc_count()) {
            firstSummonRdfId = outerTimerRdfId;
        }

        // The three carrier hits each spawn one NPC, staggered by their active/startup frames.
        if (0 == summonRdfId && (1 + expectedSpawnCnt) <= outerTimerRdf->npc_count()) {
            summonRdfId = outerTimerRdfId;
            gaugeQuotaAtSummon = npcChd.super_atk_gauge().quota();
            for (int k = 1; k <= expectedSpawnCnt; k++) {
                const auto& candChd = outerTimerRdf->npcs(k).chd();
                spawnedSpecies.push_back(candChd.species_id());
                // [REMINDER] The summoned NPCs belong to the summoner's team.
                JPH_ASSERT(npcChd.bullet_team_id() == candChd.bullet_team_id());
            }
        }

        npcCntAtEnd = outerTimerRdf->npc_count();
        hpAtEnd = npcChd.hp();

        outerTimerRdfId++;
    }

    // The NPC started ABOVE the 10% threshold.
    JPH_ASSERT(0 < hpAtShoot);
    JPH_ASSERT(npcCc.hp() < hpAtShoot * 10);
    JPH_ASSERT(1 == gaugeQuotaAtShoot);

    // ... and exactly one pistol shot took him below it without killing him.
    JPH_ASSERT(0 != hitRdfId);
    JPH_ASSERT(0 < hpAfterHit);
    JPH_ASSERT(hpAfterHit * 10 < npcCc.hp());
    JPH_ASSERT(hpAfterHit < hpAtShoot);

    // The AI cast only AFTER the threshold was crossed, and it was the NPC's own cast.
    JPH_ASSERT(0 != firstWindupRdfId);
    JPH_ASSERT(hitRdfId < firstWindupRdfId);
    /*
    [REMINDER] The windup's startup phase is a STATIONARY pose ("delay_self_vel_to_active == true"), so the summon can never happen before the first active frame -- there is no way to reach a wall during the startup phase.
    */
    JPH_ASSERT(firstWindupRdfId + summonSkill->hits(0).startup_frames() <= summonRdfId);

    // The summoned NPCs match "summonee_species_id": three staggered carriers, each one BLACKSABER1.
    JPH_ASSERT(0 != summonRdfId);
    JPH_ASSERT(expectedSpawnCnt == (int)spawnedSpecies.size());
    JPH_ASSERT(0 != firstSummonRdfId && firstSummonRdfId < summonRdfId);
    for (int k = 0; k < expectedSpawnCnt; k++) {
        JPH_ASSERT(summoneeSpeciesId == spawnedSpecies[k]);
    }

    // Gauge consumed once, no further summons, no further damage (the player shot exactly once).
    JPH_ASSERT(0 == gaugeQuotaAtSummon);
    JPH_ASSERT((1 + expectedSpawnCnt) == npcCntAtEnd);
    JPH_ASSERT(hpAfterHit == hpAtEnd);

    std::cout << "TestCase47/hpAtShoot=" << hpAtShoot << " (1/10 of " << npcCc.hp() << "), hit=" << hitRdfId << ", hpAfterHit=" << hpAfterHit << ", firstWindup=" << firstWindupRdfId << ", summon=" << summonRdfId << ", firstSummon=" << firstSummonRdfId << ", spawnedSpecies=[";
    for (int k = 0; k < (int)spawnedSpecies.size(); k++) {
        std::cout << (0 == k ? "" : ", ") << spawnedSpecies[k];
    }
    std::cout << "], gaugeQuotaAtSummon=" << gaugeQuotaAtSummon << ", npcCntAtEnd=" << npcCntAtEnd << std::endl;
    std::cout << "Passed TestCase47: Wolverine1 summoning skill used by AI\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

RenderFrame* mockWolverine1SummonStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.wolverine1();
    auto cc1 = characterConfigs[playerCh1Species];
    /*
    [REMINDER] "hull1" is the floor spanning x in [-100, 100] with its top surface at y = 100, and "hull2" is the left pillar whose right face is at x = -100.

    "Wolverine1.CapsuleRadius == 12", thus spawning at x = -70 leaves 18 world units of clearance for the retreat towards the left pillar.
    */
    playerCh1->set_x(-70);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    // Facing +x, i.e. towards the open floor while the wall is BEHIND him.
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    /*
    [REMINDER] A passive enemy-team NPC standing on the retreat path: the windup bullet's near-point hitbox (kept at the caster's
    origin) sweeps through its capsule while the windup is Active, and a character contact must NOT force-vanish the windup
    (otherwise "MhType == FromPrevHitAnyway" spawns the carriers mid-retreat instead of at the wall). "Blacksaber1TestNoVision"
    has no vision reaction, so it neither moves nor attacks and cannot disturb the geometry.
    */
    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NIdle);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.blacksaber1_test_no_vision();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(-80);
    npcCh1->set_y(100);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(0);
    npcCh1->set_q_y(0);
    npcCh1->set_q_z(0);
    npcCh1->set_q_w(1);
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(2);
    /*
    [REMINDER] "frames_to_omit_soft_pushback" is set on the NPC so the caster's body cannot push it out of the windup bullet's
    path; the bullet-vs-character contact (the one under test) is still accepted because "validateLhsCharacterContact(chd, bullet)"
    does not consult that field.
    */
    npcCh1->set_frames_to_omit_soft_pushback(100000);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

void initTest46Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockWolverine1SummonStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

bool runTestCase46(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    [TESTCASE] "Wolverine1Summon1Id" and its bullet behaviours.

    - hits[0] "windup": Melee + "FromPrevHitAnyway" + "WallImpactMeleeCollision" + infinite active frames + negative "self_lock_vel_x". It must stay in StartUp for "startup_frames", retreat Wolverine1 towards the wall behind him, then be truncated by the wall impact.
    - hits[1..3] "carriers": "BulletType::Summon" + "MultiHitType::None", NEVER a physics body and never a collision. hits[1]
      carries "simultaneous_multi_hit_cnt > 0", so hits[2] and hits[3] are created in the SAME RenderFrame that hits[1] is
      created in, and each carrier spawns the NPC of its "summonee_species_id" on its OWN first ACTIVE frame -- i.e. the stagger between the
      three summoned NPCs is a PURE "startup_frames" delay, not a multi-hit chain. Verified below by measuring the RDF gap
      between consecutive NPC spawns against the configured "startup_frames" differences.
    */
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest46Data(initializerMapData, hulls, theAllocator);

    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    // Locate "Wolverine1Summon1Id" from config instead of hardcoding the id.
    uint32_t summonSkillId = 0;
    const Skill* summonSkill = nullptr;
    for (auto& [candSkillId, candSkill] : globalConfigConsts->skill_configs()) {
        if (2 <= candSkill.hits_size() && globalPrimitiveConsts->ch_species().none() != candSkill.hits(1).summonee_species_id()) {
            summonSkillId = candSkillId;
            summonSkill = &candSkill;
            break;
        }
    }
    if (nullptr == summonSkill) {
        // [WARNING] "JPH_ASSERT" might be compiled out in a Release build, thus fail loudly instead of dereferencing a null pointer below.
        std::cerr << "TestCase46/No skill owns a 'summonee_species_id' in its 2nd hit, is 'PbSkills.WolverineSummon1' missing?" << std::endl;
        exit(1);
    }
    const BulletConfig& windupBc = summonSkill->hits(0);
    const BulletConfig& carrierBc = summonSkill->hits(1);
    JPH_ASSERT(BulletType::Summon == carrierBc.b_type());
    JPH_ASSERT(BulletType::Melee == windupBc.b_type());
    JPH_ASSERT(MultiHitType::FromPrevHitAnyway == windupBc.mh_type());
    JPH_ASSERT(windupBc.wall_impact_melee_collision());
    JPH_ASSERT(!windupBc.ground_impact_melee_collision());
    JPH_ASSERT(0 > windupBc.self_lock_vel_x());

    const uint32_t summoneeSpeciesId = carrierBc.summonee_species_id();
    const int expectedSpawnCnt = 3; // one summoned NPC per carrier hit (hits 1..3)
    JPH_ASSERT(globalPrimitiveConsts->ch_species().none() != summoneeSpeciesId);
    JPH_ASSERT(4 == summonSkill->hits_size());
    JPH_ASSERT(BulletType::Summon == summonSkill->hits(2).b_type());
    JPH_ASSERT(BulletType::Summon == summonSkill->hits(3).b_type());
    /*
    [REMINDER] "simultaneous_multi_hit_cnt" is what creates hits[i+1] within the SAME RenderFrame that hits[i] is created in
    (see "BaseBattle::addNewCharacterBulletToNextFrame"), hence all three carriers are born together and only their OWN
    "startup_frames" stagger them. NO "mh_type" chaining is involved, unlike the previous "FromPrevHitActualOrActiveTimeUp"
    scheme whose delay was (predecessor's active window + this bullet's startup).
    */
    JPH_ASSERT(0 == summonSkill->hits(0).simultaneous_multi_hit_cnt()); // else the carriers would ALSO be created on the cast frame
    JPH_ASSERT(0 < summonSkill->hits(1).simultaneous_multi_hit_cnt());  // hits[1] -> hits[2]
    JPH_ASSERT(0 < summonSkill->hits(2).simultaneous_multi_hit_cnt());  // hits[2] -> hits[3]
    JPH_ASSERT(0 == summonSkill->hits(3).simultaneous_multi_hit_cnt()); // hits[3] is the last carrier
    JPH_ASSERT(MultiHitType::None == summonSkill->hits(1).mh_type());
    JPH_ASSERT(MultiHitType::None == summonSkill->hits(2).mh_type());
    JPH_ASSERT(MultiHitType::None == summonSkill->hits(3).mh_type());
    JPH_ASSERT(summonSkill->hits(1).startup_frames() < summonSkill->hits(2).startup_frames());
    JPH_ASSERT(summonSkill->hits(2).startup_frames() < summonSkill->hits(3).startup_frames());
    // Equal spacing is what makes the "22 rdf per BlackSaber" comment on "WolverineSummonCarrier2/3" hold.
    JPH_ASSERT((summonSkill->hits(2).startup_frames() - summonSkill->hits(1).startup_frames()) == (summonSkill->hits(3).startup_frames() - summonSkill->hits(2).startup_frames()));
    JPH_ASSERT(summonSkill->hits(1).hitbox_offset_x() < summonSkill->hits(2).hitbox_offset_x());
    JPH_ASSERT(summonSkill->hits(2).hitbox_offset_x() < summonSkill->hits(3).hitbox_offset_x());
    JPH_ASSERT(windupBc.remains_upon_hit()); /* a character standing in the retreat path must not vanish the windup bullet */

    /*
    The passive enemy-team NPC placed on the retreat path by "mockWolverine1SummonStartRdf": its capsule radius is read from the
    config (iterated, not "at()", see the warning in "TestCase47") to judge when the windup bullet is overlapping its body.
    */
    const uint32_t passiveNpcSpeciesId = globalPrimitiveConsts->ch_species().blacksaber1_test_no_vision();
    float passiveNpcCapsuleRadius = 0;
    for (auto& kv : globalConfigConsts->character_configs()) {
        if (kv.first == passiveNpcSpeciesId) {
            passiveNpcCapsuleRadius = kv.second.capsule_radius();
            break;
        }
    }
    if (0 >= passiveNpcCapsuleRadius) {
        std::cerr << "TestCase46/No character config for the passive NPC species" << std::endl;
        exit(1);
    }

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int castRdfId = outerTimerRdfId + 10;
    const int secondCastRdfId = castRdfId + 40;
    const int loopRdfCnt = secondCastRdfId + 120;

    int newChaserRdfId = 0;
    const uint64_t btnCCmd = APP_EncodeInput(0, 0, 0, 0, 1, 0, 0, 0, 0, 0);

    int windupFirstRdfId = 0, windupActiveFirstRdfId = 0, windupReapedRdfId = 0;
    int summonRdfId = 0;
    int firstSummonRdfId = 0;
    float xAtCast = 0, xAtSummon = 0, yAtSummon = 0;
    int gaugeQuotaBeforeCast = -1, gaugeQuotaAtCast = -1;
    int bulletIdCounterBeforeSummon = -1, bulletIdCounterAfterSummon = -1;
    int npcIdCounterBeforeSummon = -1, npcIdCounterAfterSummon = -1;
    int npcCntAfterSummon = -1, npcCntAfterSecondCast = -1;
    std::vector<uint32_t> spawnedSpecies;
    std::vector<int> npcSpawnRdfIds; // the rdf at which npc_count reached 1, 2 and 3 respectively
    std::vector<int> carrierFirstVanishingRdfIds; // the rdf at which each carrier was first seen in "Vanishing"
    int carrierCntAtWindupReap = 0;
    int windupOverlapNpcRdfId = 0, passedNpcRdfId = 0;

    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = 0;
        if (castRdfId == outerTimerRdfId || secondCastRdfId == outerTimerRdfId) {
            inSingleInput = btnCCmd;
        }
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase46/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        const auto& p1Chd = outerTimerRdf->players(0).chd();

        if (castRdfId - 1 == outerTimerRdfId) {
            gaugeQuotaBeforeCast = p1Chd.super_atk_gauge().quota();
        }
        if (castRdfId == outerTimerRdfId) {
            /*
            [WARNING] The delayed input for "castRdfId" was already consumed while producing this very frame, i.e. the "super_atk_gauge_delta" has been deduced by now.
            */
            gaugeQuotaAtCast = p1Chd.super_atk_gauge().quota();
            xAtCast = p1Chd.x();
            bulletIdCounterBeforeSummon = outerTimerRdf->bullet_id_counter();
            npcIdCounterBeforeSummon = outerTimerRdf->npc_id_counter();
        }

        // hits[0]: the windup bullet's lifetime (scan by skill+hit so the chained carriers don't mask it).
        if (0 == windupReapedRdfId && 0 != windupFirstRdfId) {
            const Bullet* bl0 = nullptr;
            for (int bi = 0; bi < outerTimerRdf->bullet_count(); bi++) {
                const auto& cand = outerTimerRdf->bullets(bi);
                if (globalPrimitiveConsts->terminating_bullet_id() == cand.id()) break;
                if (summonSkillId == cand.skill_id() && 1 == cand.active_skill_hit()) { bl0 = &cand; break; }
            }
            if (nullptr == bl0) {
                windupReapedRdfId = outerTimerRdfId;
                /*
                [REMINDER] All three carriers are created in the SAME RenderFrame the windup starts vanishing in (because
                hits[1] carries "simultaneous_multi_hit_cnt > 0"), hence by the time the windup is reaped they must all be
                present already -- under the previous chained scheme only the 1st carrier existed here.
                */
                for (int ci = 0; ci < outerTimerRdf->bullet_count(); ci++) {
                    const auto& cand = outerTimerRdf->bullets(ci);
                    if (globalPrimitiveConsts->terminating_bullet_id() == cand.id()) break;
                    if (summonSkillId == cand.skill_id() && 1 < cand.active_skill_hit()) ++carrierCntAtWindupReap;
                }
            } else if (BulletState::StartUp == bl0->bl_state()) {
                // [REMINDER] The bullet is created with <StartUp, frames_in_bl_state = 0> and elapses exactly once per step, hence this progression must be exact.
                JPH_ASSERT((outerTimerRdfId - windupFirstRdfId) == bl0->frames_in_bl_state());
                // [REMINDER] "delay_self_vel_to_active == true" makes the startup phase a STATIONARY windup pose -- the retreat belongs to the ACTIVE phase only.
                JPH_ASSERT(std::abs(p1Chd.x() - xAtCast) < 1e-3f);
                // [REMINDER] With "delay_self_vel_to_active == true" the retreat starts only AFTER the startup phase, i.e. on the first ACTIVE frame.
                if (castRdfId + 2 + windupBc.startup_frames() <= outerTimerRdfId) {
                    JPH_ASSERT(p1Chd.x() < xAtCast);
                }
            } else if (BulletState::Active == bl0->bl_state() && 0 == windupActiveFirstRdfId) {
                windupActiveFirstRdfId = outerTimerRdfId;
            }
            /*
            The windup bullet itself (not just the caster) must go through the passive NPC's body: the hitbox is a 1x1 near-point
            at the caster's origin, which trails the caster by one rdf while the retreat is driven by the character step.
            */
            if (nullptr != bl0 && BulletState::Active == bl0->bl_state() && 0 == windupOverlapNpcRdfId && 0 < outerTimerRdf->npc_count()) {
                const auto& passiveNpcChd = outerTimerRdf->npcs(0).chd();
                if (std::abs(bl0->x() - passiveNpcChd.x()) <= passiveNpcCapsuleRadius + windupBc.hitbox_half_size_x()) {
                    windupOverlapNpcRdfId = outerTimerRdfId;
                }
            }
        }
        if (0 == passedNpcRdfId && 0 < outerTimerRdf->npc_count() && p1Chd.x() < outerTimerRdf->npcs(0).chd().x()) {
            passedNpcRdfId = outerTimerRdfId;
        }
        if (0 == windupFirstRdfId && 0 < outerTimerRdf->bullet_count()) {
            for (int bi = 0; bi < outerTimerRdf->bullet_count(); bi++) {
                const auto& cand = outerTimerRdf->bullets(bi);
                if (globalPrimitiveConsts->terminating_bullet_id() == cand.id()) break;
                if (summonSkillId == cand.skill_id() && 1 == cand.active_skill_hit()) { windupFirstRdfId = outerTimerRdfId; break; }
            }
        }

        if (0 == firstSummonRdfId && 2 <= outerTimerRdf->npc_count()) {
            firstSummonRdfId = outerTimerRdfId;
        }
        if ((int)npcSpawnRdfIds.size() < outerTimerRdf->npc_count() - 1) {
            npcSpawnRdfIds.push_back(outerTimerRdfId);
        }
        /*
        [REMINDER] A carrier enters "Vanishing" with "frames_in_bl_state == 0" exactly ONCE, on the very rdf it spawns
        its NPC (see the trip in "BaseBattle::CalcSingleStep"), hence this yields one entry per carrier, in hit order.
        */
        for (int bi = 0; bi < outerTimerRdf->bullet_count(); bi++) {
            const auto& cand = outerTimerRdf->bullets(bi);
            if (globalPrimitiveConsts->terminating_bullet_id() == cand.id()) break;
            if (summonSkillId == cand.skill_id() && 1 < cand.active_skill_hit() && BulletState::Vanishing == cand.bl_state() && 0 == cand.frames_in_bl_state()) {
                carrierFirstVanishingRdfIds.push_back(outerTimerRdfId);
            }
        }

        // The three carrier hits each spawn one NPC, staggered by their active/startup frames.
        if (0 == summonRdfId && (1 + expectedSpawnCnt) <= outerTimerRdf->npc_count()) {
            summonRdfId = outerTimerRdfId;
            xAtSummon = p1Chd.x();
            yAtSummon = p1Chd.y();
            bulletIdCounterAfterSummon = outerTimerRdf->bullet_id_counter();
            npcIdCounterAfterSummon = outerTimerRdf->npc_id_counter();
            npcCntAfterSummon = outerTimerRdf->npc_count();
            for (int i = 0; i < expectedSpawnCnt; i++) {
                const auto& candChd = outerTimerRdf->npcs(1 + i).chd();
                spawnedSpecies.push_back(candChd.species_id());
            }
        }
        if (0 != summonRdfId && secondCastRdfId < outerTimerRdfId) {
            npcCntAfterSecondCast = outerTimerRdf->npc_count();
        }

        outerTimerRdfId++;
    }

    // hits[0] assertions.
    JPH_ASSERT(0 != windupFirstRdfId);
    JPH_ASSERT(castRdfId == windupFirstRdfId);
    /*
    [REMINDER] The retreat starts on the first ACTIVE frame, so the windup becomes "Active" 10 rdfs after the cast and the
    passive NPC on the retreat path is met while the windup bullet is Active.
    */
    JPH_ASSERT(0 != windupActiveFirstRdfId);
    JPH_ASSERT(windupFirstRdfId + windupBc.startup_frames() + 1 == windupActiveFirstRdfId);
    JPH_ASSERT(0 != windupOverlapNpcRdfId);
    JPH_ASSERT(windupActiveFirstRdfId < windupOverlapNpcRdfId);
    JPH_ASSERT(0 != passedNpcRdfId);
    JPH_ASSERT(windupOverlapNpcRdfId < passedNpcRdfId);
    JPH_ASSERT(passedNpcRdfId < windupReapedRdfId); /* the character contact did not reap the windup: "RemainsUponHit" holds it until the wall impact ends the skill */
    JPH_ASSERT(0 != windupReapedRdfId && windupReapedRdfId < secondCastRdfId);
    JPH_ASSERT(1 == gaugeQuotaBeforeCast);
    JPH_ASSERT(0 == gaugeQuotaAtCast);

    // hits[1] assertions.
    JPH_ASSERT(0 != summonRdfId);
    /*
    [REMINDER] The ACTIVE phase keeps driving the retreat until the WALL stops him: this map's pillar face is at x = -100 and Wolverine1's capsule radius is 12, so he must come to rest at about x = -88, i.e. far beyond what a single frame's impulse could cover.

    Under the old "delay_self_vel_to_active == false" behaviour (one impulse at the cast frame) "xAtSummon" would be within a couple of units of "xAtCast".
    */
    JPH_ASSERT(xAtCast - 15.0f > xAtSummon);
    JPH_ASSERT(-90.0f < xAtSummon);
    JPH_ASSERT(npcIdCounterBeforeSummon + expectedSpawnCnt == npcIdCounterAfterSummon);
    // [REMINDER] Each of the three invisible carriers consumed exactly ONE bullet id.
    JPH_ASSERT(bulletIdCounterBeforeSummon + expectedSpawnCnt == bulletIdCounterAfterSummon);
    JPH_ASSERT(npcCntAfterSummon == (1 + expectedSpawnCnt));
    JPH_ASSERT(expectedSpawnCnt == (int)spawnedSpecies.size());
    JPH_ASSERT(0 != firstSummonRdfId && firstSummonRdfId < summonRdfId);
    for (int k = 0; k < expectedSpawnCnt; k++) {
        JPH_ASSERT(summoneeSpeciesId == spawnedSpecies[k]);
    }

    /*
    [REMINDER] The stagger must be EXACTLY the configured "startup_frames" difference, and it must be observable as three
    distinct spawn rdfs -- that is the whole point of driving the delay with "startup_frames" instead of "mh_type" chaining.
    */
    JPH_ASSERT(expectedSpawnCnt == carrierCntAtWindupReap);
    JPH_ASSERT(expectedSpawnCnt == (int)npcSpawnRdfIds.size());
    for (int k = 1; k < expectedSpawnCnt; k++) {
        const int actualGap = npcSpawnRdfIds[k] - npcSpawnRdfIds[k - 1];
        const int expectedGap = summonSkill->hits(k + 1).startup_frames() - summonSkill->hits(k).startup_frames();
        if (expectedGap != actualGap) {
            std::cerr << "TestCase46/Summon stagger mismatch at top=" << k << ": expected " << expectedGap << " rdf, got " << actualGap << " rdf" << std::endl;
            exit(1);
        }
    }

    /*
    [REMINDER] Every carrier must be tripped into "Vanishing" on the very rdf its NPC shows up, i.e. its "Active"
    phase is exactly ONE rdf and no "active_frames" timer is involved (see "BaseBattle::CalcSingleStep").
    */
    if (expectedSpawnCnt != (int)npcSpawnRdfIds.size() || expectedSpawnCnt != (int)carrierFirstVanishingRdfIds.size()) {
        std::cerr << "TestCase46/Unexpected spawn/vanish bookkeeping: npcSpawnRdfCnt=" << npcSpawnRdfIds.size() << ", carrierVanishingRdfCnt=" << carrierFirstVanishingRdfIds.size() << ", expected=" << expectedSpawnCnt << std::endl;
        exit(1);
    }
    for (int k = 0; k < expectedSpawnCnt; k++) {
        if (npcSpawnRdfIds[k] != carrierFirstVanishingRdfIds[k]) {
            std::cerr << "TestCase46/Carrier vanish rdf mismatch at top=" << k << ": npcSpawnRdf=" << npcSpawnRdfIds[k] << ", carrierFirstVanishingRdf=" << carrierFirstVanishingRdfIds[k] << std::endl;
            exit(1);
        }
    }

    // The gauge isn't replenishable, hence a second cast must not spawn anything.
    JPH_ASSERT(0 != npcCntAfterSecondCast);
    JPH_ASSERT(npcCntAfterSummon == npcCntAfterSecondCast);

    std::cout << "TestCase46/windupFirst=" << windupFirstRdfId << ", windupActiveFirst=" << windupActiveFirstRdfId << ", windupOverlapNpc=" << windupOverlapNpcRdfId << ", passedNpc=" << passedNpcRdfId << ", windupReaped=" << windupReapedRdfId << ", summon=" << summonRdfId << ", firstSummon=" << firstSummonRdfId << ", xAtCast=" << xAtCast << ", xAtSummon=" << xAtSummon << ", spawnedSpecies=[";
    for (int k = 0; k < (int)spawnedSpecies.size(); k++) {
        std::cout << (0 == k ? "" : ", ") << spawnedSpecies[k];
    }
    std::cout << "], npcSpawnRdfs=[";
    for (int k = 0; k < (int)npcSpawnRdfIds.size(); k++) {
        std::cout << (0 == k ? "" : ", ") << npcSpawnRdfIds[k];
    }
    std::cout << "], gaugeQuotaBeforeCast=" << gaugeQuotaBeforeCast << ", gaugeQuotaAtCast=" << gaugeQuotaAtCast << ", npcCntAfterSecondCast=" << npcCntAfterSecondCast << std::endl;
    std::cout << "Passed TestCase46: Wolverine1 summoning skill\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

void initTest45Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockRedRidinghoodAirDampingRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    {
        int receivedStIfdId = 47;
        int receivedEdIfdId = 49;
        int receivedTimerRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(receivedStIfdId) - 1;
        WsReq* req = google::protobuf::Arena::Create<WsReq>(theAllocator);
        req->set_join_index(2);
        auto peerUpsyncSnapshot = req->mutable_upsync_snapshot();
        peerUpsyncSnapshot->set_st_ifd_id(receivedStIfdId);
        for (int ifdId = receivedStIfdId; ifdId < receivedEdIfdId; ifdId++) {
            peerUpsyncSnapshot->add_cmd_list(0);
        }
        incomingUpsyncSnapshotReqs45Intime[receivedTimerRdfId] = req;
    }
}

bool runTestCase45(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest45Data(initializerMapData, hulls, theAllocator);

    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 360;

    int newChaserRdfId = 0, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;

    const float cInitBulletVelX = 6.0f * 60;
    bool sawAtk1 = false;
    int blStartUpFirstRdfId = 0, blFirstActiveRdfId = 0, blVanishedRdfId = 0, dampedFrameCnt = 0;
    float emittedX = 0, prevActiveVelX = 0, vanishedX = 0;

    while (loopRdfCnt > outerTimerRdfId) {
        if (incomingUpsyncSnapshotReqs45Intime.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs45Intime[outerTimerRdfId];
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            reusedBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
        }

        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds45, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase45/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1Chd = outerTimerRdf->players(0).chd();

        if (CharacterState::Atk1 == p1Chd.ch_state()) {
            sawAtk1 = true;
        }

        if (0 == blVanishedRdfId && 0 < outerTimerRdf->bullet_count() && globalPrimitiveConsts->terminating_bullet_id() != outerTimerRdf->bullets(0).id()) {
            auto& bl1 = outerTimerRdf->bullets(0);
            if (BulletState::StartUp == bl1.bl_state()) {
                if (0 == blStartUpFirstRdfId) {
                    blStartUpFirstRdfId = outerTimerRdfId;
                    emittedX = bl1.x();
                }
                JPH_ASSERT(cInitBulletVelX == bl1.vel_x());
            } else if (BulletState::Active == bl1.bl_state()) {
                if (0 == blFirstActiveRdfId) {
                    blFirstActiveRdfId = outerTimerRdfId;
                    JPH_ASSERT(cInitBulletVelX == bl1.vel_x());
                } else {
                    JPH_ASSERT(0 < prevActiveVelX);
                    float ratio = bl1.vel_x() / prevActiveVelX;
                    JPH_ASSERT(0.895f < ratio && ratio < 0.905f);
                    ++dampedFrameCnt;
                }
                JPH_ASSERT(0 < bl1.vel_x());
                prevActiveVelX = bl1.vel_x();
            } else if (BulletState::Vanishing == bl1.bl_state()) {
                blVanishedRdfId = outerTimerRdfId;
                JPH_ASSERT(0 == bl1.frames_in_bl_state());
                JPH_ASSERT(0 == bl1.vel_x());
                JPH_ASSERT(0 == bl1.vel_y());
                JPH_ASSERT(0 < prevActiveVelX && prevActiveVelX < 0.1f);
                vanishedX = bl1.x();
            }
        }

        outerTimerRdfId++;
    }

    JPH_ASSERT(sawAtk1);
    JPH_ASSERT(0 != blStartUpFirstRdfId);
    JPH_ASSERT(0 != blFirstActiveRdfId);
    JPH_ASSERT(0 != blVanishedRdfId);
    JPH_ASSERT(blFirstActiveRdfId < blVanishedRdfId);
    JPH_ASSERT(70 <= dampedFrameCnt && dampedFrameCnt <= 95);
    JPH_ASSERT(blVanishedRdfId - blFirstActiveRdfId < 300);
    JPH_ASSERT(70.0f > (vanishedX - emittedX));

    std::cout << "TestCase45/startUp=" << blStartUpFirstRdfId << ", firstActive=" << blFirstActiveRdfId << ", vanished=" << blVanishedRdfId << ", dampedFrameCnt=" << dampedFrameCnt << ", lastActiveVelX=" << prevActiveVelX << ", emittedX=" << emittedX << ", vanishedX=" << vanishedX << std::endl;
    std::cout << "Passed TestCase45: RedRidinghood air-damped bullet\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

/*
Grants air mobility to the players of a test start rdf. A real battle seeds "skill_tree_state" through
"CharacterBattleSpecificConfig", and the species baseline is 0, so a case that exercises an air jump or an air dash has
to state the claim it is testing instead of inheriting it.
*/
void seedAirMobilityClaims(WsReq* initializerMapData, const bool airJump, const bool airDash) {
    auto* selfParsedRdf = initializerMapData->mutable_self_parsed_rdf();
    for (int i = 0; i < selfParsedRdf->players_size(); i++) {
        auto* chd = selfParsedRdf->mutable_players(i)->mutable_chd();
        uint64_t state = chd->skill_tree_state();
        if (airJump) {
            state |= globalPrimitiveConsts->air_jump_quota_claim_mask();
        }
        if (airDash) {
            state |= globalPrimitiveConsts->air_dash_quota_claim_mask();
        }
        chd->set_skill_tree_state(state);
    }
}

bool runTestCase1(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest1Data(initializerMapData, hulls, theAllocator);
    seedAirMobilityClaims(initializerMapData, /*airJump=*/true, /*airDash=*/false);  // asserts InAirIdle2ByJump
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 4);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    int newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        // Handling TCP packets first, and then UDP packets, the same as C# side behavior.
        if (incomingDownsyncSnapshots1.count(outerTimerRdfId)) {
            DownsyncSnapshot* srvDownsyncSnapshot = incomingDownsyncSnapshots1[outerTimerRdfId];
            int outPostTimerRdfEvictedCnt = 0, outPostTimerRdfDelayedIfdEvictedCnt = 0;
            bool applied = reusedBattle->OnDownsyncSnapshotReceived(srvDownsyncSnapshot, &outPostTimerRdfEvictedCnt, &outPostTimerRdfDelayedIfdEvictedCnt, &newChaserRdfId, &newLcacIfdId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            if (0 == srvDownsyncSnapshot->st_ifd_id()) {
                JPH_ASSERT(25 == newLcacIfdId);
                JPH_ASSERT(25 == minPlayerInputFrontId);
            } else if (26 == srvDownsyncSnapshot->st_ifd_id()) {
                JPH_ASSERT(57 == newLcacIfdId);
            }
        }
        if (incomingUpsyncSnapshotReqs1.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs1[outerTimerRdfId]; 
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            auto peerJoinIndex = req->join_index();
            bool applied = reusedBattle->OnUpsyncSnapshotReceived(peerJoinIndex, peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            if (13 == peerUpsyncSnapshot.st_ifd_id()) {
                JPH_ASSERT(BaseBattle::ConvertToFirstUsedRenderFrameId(13) == newChaserRdfId);
                JPH_ASSERT(-1 == reusedBattle->lcacIfdId);
            } else if (0 == peerUpsyncSnapshot.st_ifd_id()) {
                JPH_ASSERT(2 == newChaserRdfId);
                JPH_ASSERT(-1 == reusedBattle->lcacIfdId);
            } else if (29 == peerUpsyncSnapshot.st_ifd_id()) {
                JPH_ASSERT(118 == newChaserRdfId);
                JPH_ASSERT(25 == reusedBattle->lcacIfdId);
            } else if (26 == peerUpsyncSnapshot.st_ifd_id()) {
                JPH_ASSERT(106 == newChaserRdfId);
                JPH_ASSERT(25 == reusedBattle->lcacIfdId);
            }
        }
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds1, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        int chaserRdfIdEd = newChaserRdfId + globalPrimitiveConsts->max_chasing_render_frames_per_update();
        if (chaserRdfIdEd > outerTimerRdfId) {
            chaserRdfIdEd = outerTimerRdfId;
        }
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        const uint64_t ud1 = BaseBattleCollisionFilter::calcPlayerUserData(p1.join_index());
        auto& p2 = outerTimerRdf->players(1);
        auto& p2Chd = p2.chd();
        const uint64_t ud2 = BaseBattleCollisionFilter::calcPlayerUserData(p2.join_index());

        if (227 <= outerTimerRdfId && outerTimerRdfId < 251) {
            //shouldPrint = true;
        }

        if (680 <= outerTimerRdfId && outerTimerRdfId < 705) {
            //shouldPrint = true;
        }
        
        if (770 <= outerTimerRdfId && outerTimerRdfId < 1000) {
            //shouldPrint = true;
        }
        
        if (shouldPrint) {
            std::cout << "TestCase1/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud1=" << ud1 << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), gud=" << p1Chd.ground_ud() << "\n\tp2Chd ud2=" << ud2 << ", cs=" << p2Chd.ch_state() << ", fc=" << p2Chd.frames_in_ch_state() << ", dir=(" << p2Chd.q_x() << ", " << p2Chd.q_y() << ", " << p2Chd.q_z() << ", " << p2Chd.q_w() << "), pos=(" << p2Chd.x() << ", " << p2Chd.y() << "), vel=(" << p2Chd.vel_x() << ", " << p2Chd.vel_y() << ")" << std::endl;
        }

        if (20 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::InAirIdle1NoJump == p1Chd.ch_state());
        } else if (62 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Idle1 == p1Chd.ch_state());
        } else if (63 <= outerTimerRdfId && outerTimerRdfId < 80) {
            int p1Expectedfc = outerTimerRdfId - 63;
            const Skill* skill = nullptr;
            const BulletConfig* bulletConfig = nullptr;
            uint32_t p1ChdActiveSkillId = p1Chd.active_skill_id();
            int p1ChdActiveSkillHit = p1Chd.active_skill_hit();
            reusedBattle->FindBulletConfig(p1ChdActiveSkillId, p1ChdActiveSkillHit, skill, bulletConfig, globalConfigConsts->skill_configs());
            JPH_ASSERT(nullptr != skill && nullptr != bulletConfig);
            int p1ExpectedFramesToRecover = skill->recovery_frames() - (p1Expectedfc);
            JPH_ASSERT(CharacterState::Atk1 == p1Chd.ch_state());
            JPH_ASSERT(p1Expectedfc == p1Chd.frames_in_ch_state());
            JPH_ASSERT(p1ExpectedFramesToRecover == p1Chd.frames_to_recover());
        } else if (80 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Idle1 == p1Chd.ch_state());
        } else if (231 <= outerTimerRdfId && outerTimerRdfId <= 250) {
            JPH_ASSERT(CharacterState::InAirIdle1ByJump == p1Chd.ch_state());
        } else if (703 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Sliding == p1Chd.ch_state());
        } else if (707 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Sliding == p1Chd.ch_state());
            JPH_ASSERT(0 < p1Chd.vel_x());
        } else if (770 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::OnWallIdle1 == p1Chd.ch_state());
        } else if (775 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::InAirIdle1ByWallJump == p1Chd.ch_state());
            JPH_ASSERT(0 < p1Chd.vel_y());
        } else if (795 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::OnWallIdle1 == p1Chd.ch_state());
        } else if (810 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::InAirIdle1ByWallJump == p1Chd.ch_state());
            JPH_ASSERT(0 > p1Chd.vel_x());
        } else if (848 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::InAirIdle2ByJump == p1Chd.ch_state());
            JPH_ASSERT(0 > p1Chd.vel_x());
        }
        
        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase1: Basic wall jumping\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   
    return true;
}

bool runTestCase2(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest2Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 30);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);

    CharacterState oldP1ChdState = Idle1;
    int oldP1FramesInChState = 0;
    int oldP1LowerPartRdfCnt = 0;

    int inheritedWalkingStarterRdfCnt1st = 0;
    int walkingToWalkingAtk1TransitionRdfId1st = 0;
    int walkingAtk1ToIdleTransitionRdfId1St = 0;

    int inheritedWalkingStarterRdfCnt2nd = 0;
    int walkingToWalkingAtk1TransitionRdfId2nd = 0;
    int walkingAtk1ToWalkingTransitionRdfId2nd = 0;

    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        // Handling TCP packets first, and then UDP packets, the same as C# side behavior.
        if (incomingDownsyncSnapshots2.count(outerTimerRdfId)) {
            DownsyncSnapshot* srvDownsyncSnapshot = incomingDownsyncSnapshots2[outerTimerRdfId];
            int outPostTimerRdfEvictedCnt = 0, outPostTimerRdfDelayedIfdEvictedCnt = 0;
            bool applied = reusedBattle->OnDownsyncSnapshotReceived(srvDownsyncSnapshot, &outPostTimerRdfEvictedCnt, &outPostTimerRdfDelayedIfdEvictedCnt, &newChaserRdfId, &newLcacIfdId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            if (0 == srvDownsyncSnapshot->st_ifd_id()) {
                JPH_ASSERT(25 == newLcacIfdId);
            } else if (1100 == srvDownsyncSnapshot->ref_rdf_id()) {
                JPH_ASSERT(271 == newLcacIfdId);
                JPH_ASSERT(18 == outPostTimerRdfEvictedCnt);
                JPH_ASSERT(0 == outPostTimerRdfDelayedIfdEvictedCnt);
                JPH_ASSERT(srvDownsyncSnapshot->ref_rdf_id() == reusedBattle->timerRdfId);
                JPH_ASSERT(srvDownsyncSnapshot->ref_rdf_id() == newChaserRdfId);
                JPH_ASSERT(srvDownsyncSnapshot->ref_rdf_id() == reusedBattle->chaserRdfIdLowerBound);
                outerTimerRdfId = reusedBattle->timerRdfId;
            }
        }
        if (incomingUpsyncSnapshotReqs2.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs2[outerTimerRdfId];
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            bool applied = reusedBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            if (13 == peerUpsyncSnapshot.st_ifd_id()) {
                JPH_ASSERT(BaseBattle::ConvertToFirstUsedRenderFrameId(13) == newChaserRdfId);
                JPH_ASSERT(-1 == reusedBattle->lcacIfdId);
            } else if (0 == peerUpsyncSnapshot.st_ifd_id()) {
                JPH_ASSERT(BaseBattle::ConvertToFirstUsedRenderFrameId(0) == newChaserRdfId);
                JPH_ASSERT(-1 == reusedBattle->lcacIfdId);
            } else if (29 == peerUpsyncSnapshot.st_ifd_id()) {
                JPH_ASSERT(118 == newChaserRdfId);
                JPH_ASSERT(25 == reusedBattle->lcacIfdId);
            } else if (26 == peerUpsyncSnapshot.st_ifd_id()) {
                JPH_ASSERT(106 == newChaserRdfId);
                JPH_ASSERT(25 == reusedBattle->lcacIfdId);
            }
        }
        int oldIfdEdFrameId = reusedBattle->ifdBuffer.EdFrameId;
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds2, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        if (1100 == outerTimerRdfId) {
            // i.e. locally prefabbed to-be-used "delayedIfdId" after resynced (by pumping up "timerRdfId" without downsynced matching cmds to use)
            JPH_ASSERT(outerTimerRdfId == reusedBattle->timerRdfId);
            int newIfdEdFrameId = reusedBattle->ifdBuffer.EdFrameId;
            JPH_ASSERT(oldIfdEdFrameId+4 == newIfdEdFrameId);
        }
        int chaserRdfIdEd = newChaserRdfId + globalPrimitiveConsts->max_chasing_render_frames_per_update();
        if (chaserRdfIdEd > outerTimerRdfId) {
            chaserRdfIdEd = outerTimerRdfId;
        }
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto ud1 = BaseBattleCollisionFilter::calcPlayerUserData(p1.join_index());
        auto& p2 = outerTimerRdf->players(1);
        auto& p2Chd = p2.chd();
        auto ud2 = BaseBattleCollisionFilter::calcPlayerUserData(p2.join_index());

        if (Walking == oldP1ChdState && WalkingAtk1 == p1Chd.ch_state()) {
            if (0 == walkingToWalkingAtk1TransitionRdfId1st) {
                walkingToWalkingAtk1TransitionRdfId1st = outerTimerRdfId;
                inheritedWalkingStarterRdfCnt1st = oldP1FramesInChState;
            } else if (0 == walkingToWalkingAtk1TransitionRdfId2nd) {
                walkingToWalkingAtk1TransitionRdfId2nd = outerTimerRdfId;
                inheritedWalkingStarterRdfCnt2nd = oldP1FramesInChState;
            }
            
            //shouldPrint = true;
        }

        if (WalkingAtk1 == oldP1ChdState && WalkingAtk1 != p1Chd.ch_state()) {
            if (0 == walkingAtk1ToIdleTransitionRdfId1St && Idle1 == p1Chd.ch_state()) {
                walkingAtk1ToIdleTransitionRdfId1St = outerTimerRdfId;
            } else if (0 == walkingAtk1ToWalkingTransitionRdfId2nd && Walking == p1Chd.ch_state()) {
                walkingAtk1ToWalkingTransitionRdfId2nd = outerTimerRdfId;
            }
            //shouldPrint = true;
        }

        if (outerTimerRdfId <= 100) {
            //shouldPrint = true;
        }
        
        if (shouldPrint) {
            std::cout << "TestCase2/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud1=" << ud1 << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), gud=" << p1Chd.ground_ud() << "\n\tp2Chd ud2=" << ud2 << ", cs=" << p2Chd.ch_state() << ", fc=" << p2Chd.frames_in_ch_state() << ", dir=(" << p2Chd.q_x() << ", " << p2Chd.q_y() << ", " << p2Chd.q_z() << ", " << p2Chd.q_w() << "), pos=(" << p2Chd.x() << ", " << p2Chd.y() << "), vel=(" << p2Chd.vel_x() << ", " << p2Chd.vel_y() << ")" << std::endl;
        }

        if (20 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::InAirIdle1NoJump == p1Chd.ch_state());
        } else if (62 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Walking == p1Chd.ch_state());
        } else if (63 <= outerTimerRdfId && outerTimerRdfId < 80) {
            JPH_ASSERT(CharacterState::WalkingAtk1 == p1Chd.ch_state());
            int p1Expectedfc = outerTimerRdfId - 63;
            const Skill* skill = nullptr;
            const BulletConfig* bulletConfig = nullptr;
            uint32_t p1ChdActiveSkillId = p1Chd.active_skill_id();
            int p1ChdActiveSkillHit = p1Chd.active_skill_hit();
            reusedBattle->FindBulletConfig(p1ChdActiveSkillId, p1ChdActiveSkillHit, skill, bulletConfig, globalConfigConsts->skill_configs());
            JPH_ASSERT(nullptr != skill && nullptr != bulletConfig);
        } else if (80 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Idle1 == p1Chd.ch_state());
        } else if (326 <= outerTimerRdfId && outerTimerRdfId < 340) {
            JPH_ASSERT(CharacterState::WalkingAtk1 == p1Chd.ch_state());
        } else if (340 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Walking == p1Chd.ch_state());
        }

        if (0 != walkingToWalkingAtk1TransitionRdfId1st && walkingToWalkingAtk1TransitionRdfId1st < outerTimerRdfId && WalkingAtk1 == p1Chd.ch_state() 
            && 
            (
                (0 == walkingAtk1ToIdleTransitionRdfId1St || walkingAtk1ToIdleTransitionRdfId1St > outerTimerRdfId)
                && 
                (0 == walkingToWalkingAtk1TransitionRdfId2nd)
                && 
                (0 == walkingAtk1ToWalkingTransitionRdfId2nd)
            )
            ) {
            // [Continuity] Forward transition and normal elapsing during "WalkingAtk1"
            JPH_ASSERT(p1Chd.frames_in_ch_state() == (outerTimerRdfId-walkingToWalkingAtk1TransitionRdfId1st));
            JPH_ASSERT(p1Chd.lower_part_rdf_cnt() == (outerTimerRdfId-walkingToWalkingAtk1TransitionRdfId1st) + inheritedWalkingStarterRdfCnt1st + 1);
        }

        if (0 != walkingAtk1ToIdleTransitionRdfId1St && walkingAtk1ToIdleTransitionRdfId1St < outerTimerRdfId && Idle1 == p1Chd.ch_state()
            &&
            (
                (0 == walkingToWalkingAtk1TransitionRdfId2nd)
                &&
                (0 == walkingAtk1ToWalkingTransitionRdfId2nd)
            )) {
            // Abrupt "WalkingAtk1->Idle1" transition and normal elapsing during "Idle1"
            JPH_ASSERT(p1Chd.lower_part_rdf_cnt() == globalPrimitiveConsts->terminating_lower_part_rdf_cnt());
        }

        if (0 != walkingToWalkingAtk1TransitionRdfId2nd && walkingToWalkingAtk1TransitionRdfId2nd < outerTimerRdfId && WalkingAtk1 == p1Chd.ch_state() && (0 == walkingAtk1ToWalkingTransitionRdfId2nd || walkingAtk1ToWalkingTransitionRdfId2nd > outerTimerRdfId)) {
            // [Continuity] Forward transition and normal elapsing during "WalkingAtk1"
            JPH_ASSERT(p1Chd.frames_in_ch_state() == (outerTimerRdfId - walkingToWalkingAtk1TransitionRdfId2nd));
            JPH_ASSERT(p1Chd.lower_part_rdf_cnt() == (outerTimerRdfId - walkingToWalkingAtk1TransitionRdfId2nd) + inheritedWalkingStarterRdfCnt2nd + 1);
        }

        if (0 != walkingAtk1ToWalkingTransitionRdfId2nd && walkingAtk1ToWalkingTransitionRdfId2nd < outerTimerRdfId && Walking == p1Chd.ch_state()) {
            // [Continuity] Reverse transition and normal elapsing during "Walking"
            JPH_ASSERT(p1Chd.frames_in_ch_state() == (outerTimerRdfId - walkingToWalkingAtk1TransitionRdfId2nd) + inheritedWalkingStarterRdfCnt2nd + 1);
            JPH_ASSERT(p1Chd.lower_part_rdf_cnt() == globalPrimitiveConsts->terminating_lower_part_rdf_cnt());
        }

        oldP1ChdState = p1Chd.ch_state();
        oldP1FramesInChState = p1Chd.frames_in_ch_state();
        oldP1LowerPartRdfCnt = p1Chd.lower_part_rdf_cnt();
        outerTimerRdfId++;
    }

    JPH_ASSERT(0 != inheritedWalkingStarterRdfCnt1st);
    JPH_ASSERT(0 != walkingToWalkingAtk1TransitionRdfId1st);
    JPH_ASSERT(0 != walkingAtk1ToIdleTransitionRdfId1St);

    JPH_ASSERT(0 != inheritedWalkingStarterRdfCnt2nd);
    JPH_ASSERT(0 != walkingToWalkingAtk1TransitionRdfId2nd);
    JPH_ASSERT(0 != walkingAtk1ToWalkingTransitionRdfId2nd);

    std::cout << "Passed TestCase2: WalkingAtk1 state transitions with inheritedWalkingStarterRdfCnt1st=" << inheritedWalkingStarterRdfCnt1st << ", walkingToWalkingAtk1TransitionRdfId1st=" << walkingToWalkingAtk1TransitionRdfId1st << ", walkingAtk1ToIdleTransitionRdfId1St=" << walkingAtk1ToIdleTransitionRdfId1St << "; inheritedWalkingStarterRdfCnt2nd=" << inheritedWalkingStarterRdfCnt2nd << ", walkingToWalkingAtk1TransitionRdfId2nd=" << walkingToWalkingAtk1TransitionRdfId2nd << ", walkingAtk1ToWalkingTransitionRdfId2nd=" << walkingAtk1ToWalkingTransitionRdfId2nd << "\n" << std::endl;

    theAllocator->Reset();
    reusedBattle->Clear();   
    return true;
}

bool runTestCase3(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest3Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 30);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int lastSentIfdId = -1;
    int timerRdfId = -1, chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, oldUdpLcacIfdId = -1, toGenIfdId = -1, localRequiredIfdId = -1;
    int newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        bool ok1 = reusedBattle->GetRdfAndIfdIds(&timerRdfId, &newChaserRdfId, &chaserRdfIdLowerBound, &oldLcacIfdId, &oldUdpLcacIfdId, &toGenIfdId, &localRequiredIfdId);
        // Handling TCP packets first, and then UDP packets, the same as C# side behavior.
        if (incomingDownsyncSnapshots3.count(outerTimerRdfId)) {
            DownsyncSnapshot* srvDownsyncSnapshot = incomingDownsyncSnapshots3[outerTimerRdfId];
            int outPostTimerRdfEvictedCnt = 0, outPostTimerRdfDelayedIfdEvictedCnt = 0;
            bool applied = reusedBattle->OnDownsyncSnapshotReceived(srvDownsyncSnapshot, &outPostTimerRdfEvictedCnt, &outPostTimerRdfDelayedIfdEvictedCnt, &newChaserRdfId, &newLcacIfdId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            if (0 == srvDownsyncSnapshot->st_ifd_id()) {
                JPH_ASSERT(25 == newLcacIfdId);
            } else if (780 == srvDownsyncSnapshot->ref_rdf_id()) {
                JPH_ASSERT(190 == newLcacIfdId); // Drags "lcacIfdId" forward regardless of discontinuity
                JPH_ASSERT(0 == outPostTimerRdfEvictedCnt);
                JPH_ASSERT(0 == outPostTimerRdfDelayedIfdEvictedCnt);
                JPH_ASSERT(outerTimerRdfId == reusedBattle->timerRdfId);
                // no eviction occurred
            }
        }
        if (incomingUpsyncSnapshotReqs3.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs3[outerTimerRdfId];
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            bool applied = reusedBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            if (13 == peerUpsyncSnapshot.st_ifd_id()) {
                JPH_ASSERT(54 == newChaserRdfId);
                JPH_ASSERT(-1 == reusedBattle->lcacIfdId);
            } else if (0 == peerUpsyncSnapshot.st_ifd_id()) {
                JPH_ASSERT(2 == newChaserRdfId);
                JPH_ASSERT(-1 == reusedBattle->lcacIfdId);
            } else if (29 == peerUpsyncSnapshot.st_ifd_id()) {
                JPH_ASSERT(118 == newChaserRdfId);
                JPH_ASSERT(25 == reusedBattle->lcacIfdId);
            } else if (26 == peerUpsyncSnapshot.st_ifd_id()) {
                JPH_ASSERT(106 == newChaserRdfId);
                JPH_ASSERT(25 == reusedBattle->lcacIfdId);
            }
        }
        int oldIfdEdFrameId = reusedBattle->ifdBuffer.EdFrameId;
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds1, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        int chaserRdfIdEd = newChaserRdfId + globalPrimitiveConsts->max_chasing_render_frames_per_update();
        if (chaserRdfIdEd > outerTimerRdfId) {
            chaserRdfIdEd = outerTimerRdfId;
        }
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        if (lastSentIfdId < toGenIfdId) {
            long bytesCnts = pbBufferSizeLimit;
            int proposedBatchIfdIdSt = lastSentIfdId + 1;
            int proposedBatchIfdIdEd = toGenIfdId + 1;
            int lastIfdId = -1;
            reusedBattle->ProduceUpsyncSnapshotRequest(0, proposedBatchIfdIdSt, proposedBatchIfdIdEd, &lastIfdId, upsyncSnapshotBuffer, &bytesCnts);
            if (0 < bytesCnts) {
                JPH_ASSERT(-1 != lastIfdId);
                lastSentIfdId = lastIfdId;
            }
        }
        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase3: lcacIfdId changes\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   
    return true;
}

bool runTestCase4(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest4Data(initializerMapData, hulls, theAllocator);
    reusedBattle->SetFrameLogEnabled(true);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 0);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int newChaserRdfId = 0;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    int newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    while (loopRdfCnt > outerTimerRdfId) {
        if (incomingDownsyncSnapshots4.count(outerTimerRdfId)) {
            DownsyncSnapshot* srvDownsyncSnapshot = incomingDownsyncSnapshots4[outerTimerRdfId];
            int outPostTimerRdfEvictedCnt = 0, outPostTimerRdfDelayedIfdEvictedCnt = 0;
            bool applied = reusedBattle->OnDownsyncSnapshotReceived(srvDownsyncSnapshot, &outPostTimerRdfEvictedCnt, &outPostTimerRdfDelayedIfdEvictedCnt, &newChaserRdfId, &newLcacIfdId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            if (srvDownsyncSnapshot->has_ref_step_result()) {
                const StepResult& srcStepResult = srvDownsyncSnapshot->ref_step_result();
                StepResult* adoptedStepResult = reusedBattle->stepResultBuffer.GetByFrameId(srvDownsyncSnapshot->ref_rdf_id());
                JPH_ASSERT(nullptr != adoptedStepResult);
                JPH_ASSERT(1 == adoptedStepResult->aiming_ray_count());
                JPH_ASSERT(srcStepResult.aiming_rays(0).offender_ud() == adoptedStepResult->aiming_rays(0).offender_ud());
                JPH_ASSERT(srcStepResult.aiming_rays(0).st_x() == adoptedStepResult->aiming_rays(0).st_x());
                JPH_ASSERT(srcStepResult.aiming_rays(0).ed_x() == adoptedStepResult->aiming_rays(0).ed_x());
                JPH_ASSERT(1 == adoptedStepResult->fulfilled_triggers_cnt());
                JPH_ASSERT(7 == adoptedStepResult->fulfilled_triggers(0).id());
                JPH_ASSERT(3 == adoptedStepResult->fulfilled_triggers(0).group_id());
                JPH_ASSERT(1 == adoptedStepResult->prepared_trigger_uds_cnt());
                JPH_ASSERT(0xFEDCBA987ull == adoptedStepResult->prepared_trigger_uds(0));

                /*
                [WARNING] The adopted step result lives on "pbSemiPermAllocator": re-adopting the same snapshot must
                reuse its arena-backed fields in place, otherwise every snapshot would allocate fresh blocks that are
                never returned.
                */
                const uint64_t spaceBeforeRecopy = reusedBattle->pbSemiPermAllocator.SpaceAllocated();
                int outPostTimerRdfEvictedCnt2 = 0, outPostTimerRdfDelayedIfdEvictedCnt2 = 0;
                reusedBattle->OnDownsyncSnapshotReceived(srvDownsyncSnapshot, &outPostTimerRdfEvictedCnt2, &outPostTimerRdfDelayedIfdEvictedCnt2, &newChaserRdfId, &newLcacIfdId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
                JPH_ASSERT(spaceBeforeRecopy == reusedBattle->pbSemiPermAllocator.SpaceAllocated());
                JPH_ASSERT(1 == adoptedStepResult->aiming_ray_count());
                JPH_ASSERT(1 == adoptedStepResult->fulfilled_triggers_cnt() && 7 == adoptedStepResult->fulfilled_triggers(0).id());
                JPH_ASSERT(1 == adoptedStepResult->prepared_trigger_uds_cnt() && 0xFEDCBA987ull == adoptedStepResult->prepared_trigger_uds(0));

                // A snapshot whose step result has no aiming rays and count 0 -> the copied step result gets 0 rays.
                DownsyncSnapshot dedicatedSnap;
                dedicatedSnap.CopyFrom(*srvDownsyncSnapshot);
                dedicatedSnap.mutable_ref_step_result()->clear_aiming_rays();
                dedicatedSnap.mutable_ref_step_result()->set_aiming_ray_count(0);
                reusedBattle->OnDownsyncSnapshotReceived(&dedicatedSnap, &outPostTimerRdfEvictedCnt2, &outPostTimerRdfDelayedIfdEvictedCnt2, &newChaserRdfId, &newLcacIfdId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
                JPH_ASSERT(0 == adoptedStepResult->aiming_ray_count());
            }
        }
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds4, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        int chaserRdfIdEd = newChaserRdfId + globalPrimitiveConsts->max_chasing_render_frames_per_update();
        if (chaserRdfIdEd > outerTimerRdfId) {
            chaserRdfIdEd = outerTimerRdfId;
        }
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);
        if (17 == outerTimerRdfId) {
            JPH_ASSERT(reusedBattle->chaserRdfIdLowerBound == outerTimerRdfId + 1);
            auto frameLog = reusedBattle->frameLogBuffer.GetByFrameId(reusedBattle->chaserRdfIdLowerBound);
            JPH_ASSERT(frameLog->rdf().id() == reusedBattle->chaserRdfIdLowerBound);
            JPH_ASSERT(frameLog->chaser_rdf_id_lower_bound_snatched());
        }
        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase4: Advanced RefRdf in DownsyncSnapshot\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   
    return true;
}

bool runTestCase5(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest5Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 0);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int lastSentIfdId = -1;
    int timerRdfId = -1, chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, toGenIfdId = -1, localRequiredIfdId = -1;
    int newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        if (incomingDownsyncSnapshots5.count(outerTimerRdfId)) {
            DownsyncSnapshot* srvDownsyncSnapshot = incomingDownsyncSnapshots5[outerTimerRdfId];
            int outPostTimerRdfEvictedCnt = 0, outPostTimerRdfDelayedIfdEvictedCnt = 0;
            bool applied = reusedBattle->OnDownsyncSnapshotReceived(srvDownsyncSnapshot, &outPostTimerRdfEvictedCnt, &outPostTimerRdfDelayedIfdEvictedCnt, &newChaserRdfId, &newLcacIfdId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            if (0 == srvDownsyncSnapshot->st_ifd_id()) {
                JPH_ASSERT(25 == newLcacIfdId);
                JPH_ASSERT(25 == minPlayerInputFrontId && 25 == maxPlayerInputFrontId);
            } else if (26 == srvDownsyncSnapshot->st_ifd_id()) {
                JPH_ASSERT(57 == newLcacIfdId);
            }
        }
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds4, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        int chaserRdfIdEd = newChaserRdfId + globalPrimitiveConsts->max_chasing_render_frames_per_update();
        if (chaserRdfIdEd > outerTimerRdfId) {
            chaserRdfIdEd = outerTimerRdfId;
        }
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);
        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase5: More DownsyncSnapshot tests\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   
    return true;
}

bool runTestCase6(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest6Data(initializerMapData, hulls, theAllocator);
    
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    FrontendBattle* referenceBattle = static_cast<FrontendBattle*>(FRONTEND_CreateBattle(512, true));
    
    referenceBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;
    int referenceBattleChaserRdfId = -1, referenceBattleChaserRdfIdLowerBound = -1, referenceBattleOldLcacIfdId = -1, referenceBattleNewLcacIfdId = -1, referenceBattleMaxPlayerInputFrontId = 0, referenceBattleMinPlayerInputFrontId = 0;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    jtshared::RenderFrame* referenceBattleOutRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    jtshared::StepResult*  outStepResult = google::protobuf::Arena::Create<StepResult>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        if (incomingUpsyncSnapshotReqs6Intime.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs6Intime[outerTimerRdfId];
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            referenceBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newReferenceBattleChaserRdfId, &newUdpLcacIfdId, &referenceBattleMaxPlayerInputFrontId, &referenceBattleMinPlayerInputFrontId);
        }

        if (incomingUpsyncSnapshotReqs6Rollback.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs6Rollback[outerTimerRdfId];
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            reusedBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            if (155 == outerTimerRdfId) {
                JPH_ASSERT(BaseBattle::ConvertToFirstUsedRenderFrameId(1) == newChaserRdfId);
            } else if (300 == outerTimerRdfId) {
                JPH_ASSERT(178 == newChaserRdfId);
            } else if (320 == outerTimerRdfId) {
                JPH_ASSERT(BaseBattle::ConvertToFirstUsedRenderFrameId(26) == newChaserRdfId);
            } else if (330 == outerTimerRdfId) {
                JPH_ASSERT(BaseBattle::ConvertToFirstUsedRenderFrameId(60) == newChaserRdfId);
            }
        }

        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds4, outerTimerRdfId);
        bool referenceBattleCmdInjected = FRONTEND_UpsertSelfCmd(referenceBattle, inSingleInput, &newReferenceBattleChaserRdfId);
        if (!referenceBattleCmdInjected) {
            std::cerr << "Failed to inject cmd to referenceBattle for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_ChaseRolledBackRdfs(referenceBattle, &newReferenceBattleChaserRdfId, true);
        FRONTEND_Step(referenceBattle);

        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
       
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);
        if (155 == outerTimerRdfId) {
            int lastToBeConsistentRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(25) + 1;
            for (int recRdfId = 1; recRdfId <= lastToBeConsistentRdfId; recRdfId++) {
                auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(recRdfId);
                auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(recRdfId);
                BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
            }
        } else if (320 == outerTimerRdfId) {
            int lastToBeConsistentRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(59) + 1;  
            auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(lastToBeConsistentRdfId);
            auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(lastToBeConsistentRdfId);
            BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
        } else if (330 == outerTimerRdfId) {
            int lastToBeConsistentRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(60) + 1;
            for (int tRdfId = globalPrimitiveConsts->starting_render_frame_id(); tRdfId <= lastToBeConsistentRdfId; tRdfId++) {
                auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(tRdfId);
                auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(tRdfId);
                BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
            }
        }
        outerTimerRdfId++;

        // Printing
        if (0 < outerTimerRdfId) {
            int delayedIfdId = BaseBattle::ConvertToDelayedInputFrameId(outerTimerRdfId);

            // Fetch reference battle rdf
            InputFrameDownsync* referenceBattleDelayedIfd = referenceBattle->ifdBuffer.GetByFrameId(delayedIfdId);
            memset(rdfFetchBuffer, 0, sizeof(rdfFetchBuffer));
            long outBytesCnt = pbBufferSizeLimit;
            APP_GetRdf(referenceBattle, outerTimerRdfId, rdfFetchBuffer, &outBytesCnt);
            referenceBattleOutRdf->ParseFromArray(rdfFetchBuffer, outBytesCnt);
          
            // Fetch rollback battle rdf
            InputFrameDownsync* delayedIfd = reusedBattle->ifdBuffer.GetByFrameId(delayedIfdId);
            memset(rdfFetchBuffer, 0, sizeof(rdfFetchBuffer));
            outBytesCnt = pbBufferSizeLimit;
            APP_GetRdf(reusedBattle, outerTimerRdfId, rdfFetchBuffer, &outBytesCnt);
            outRdf->ParseFromArray(rdfFetchBuffer, outBytesCnt);

            // Fetch rollback battle step result
            memset(stepResultFetchBuffer, 0, sizeof(stepResultFetchBuffer));
            outBytesCnt = pbBufferSizeLimit;
            APP_GetStepResult(reusedBattle, outerTimerRdfId, stepResultFetchBuffer, &outBytesCnt);
            outStepResult->ParseFromArray(stepResultFetchBuffer, outBytesCnt);
        }
    }

    std::cout << "Passed TestCase6: Basic rollback-chasing\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   
    APP_DestroyBattle(referenceBattle);
    return true;
}

bool runTestCase7(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest7Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    FrontendBattle* referenceBattle = static_cast<FrontendBattle*>(FRONTEND_CreateBattle(512, true));
    referenceBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 69;
    int printIntervalRdfCnt = (1 << 4);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;
    int referenceBattleChaserRdfId = -1, referenceBattleChaserRdfIdLowerBound = -1, referenceBattleOldLcacIfdId = -1, referenceBattleNewLcacIfdId = -1, referenceBattleMaxPlayerInputFrontId = 0, referenceBattleMinPlayerInputFrontId = 0;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    jtshared::RenderFrame* referenceBattleOutRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        if (incomingUpsyncSnapshotReqs7Intime.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs7Intime[outerTimerRdfId];
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            referenceBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newReferenceBattleChaserRdfId, &newUdpLcacIfdId, &referenceBattleMaxPlayerInputFrontId, &referenceBattleMinPlayerInputFrontId);
            //shouldPrint = true;
        }

        if (incomingUpsyncSnapshotReqs7Rollback.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs7Rollback[outerTimerRdfId];
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            reusedBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            //shouldPrint = true;
            if (68 == outerTimerRdfId) {
                JPH_ASSERT(66 == newChaserRdfId);
            }
        }

        uint64_t inSingleInput = 0;
        bool referenceBattleCmdInjected = FRONTEND_UpsertSelfCmd(referenceBattle, inSingleInput, &newReferenceBattleChaserRdfId);
        if (!referenceBattleCmdInjected) {
            std::cerr << "Failed to inject cmd to referenceBattle for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        int referenceBattleChaserRdfIdEd = outerTimerRdfId;
        FRONTEND_ChaseRolledBackRdfs(referenceBattle, &newReferenceBattleChaserRdfId, true);
        FRONTEND_Step(referenceBattle);

        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        int chaserRdfIdEd = outerTimerRdfId;
       
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);
        if (68 == outerTimerRdfId) {
            int lastToBeConsistentRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(17) + 1;
            if (lastToBeConsistentRdfId > loopRdfCnt) {
                lastToBeConsistentRdfId = loopRdfCnt;
            }
            for (int tRdfId = globalPrimitiveConsts->starting_render_frame_id(); tRdfId <= lastToBeConsistentRdfId; tRdfId++) {
                auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(tRdfId);
                auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(tRdfId);
                BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
            }
        }
        outerTimerRdfId++;

        //shouldPrint |= (outerTimerRdfId >= loopRdfCnt);
        // Printing
        if (0 < outerTimerRdfId && shouldPrint) {
            int delayedIfdId = BaseBattle::ConvertToDelayedInputFrameId(outerTimerRdfId);

            // Fetch reference battle rdf
            InputFrameDownsync* referenceBattleDelayedIfd = referenceBattle->ifdBuffer.GetByFrameId(delayedIfdId);
            memset(rdfFetchBuffer, 0, sizeof(rdfFetchBuffer));
            long outBytesCnt = pbBufferSizeLimit;
            APP_GetRdf(referenceBattle, outerTimerRdfId, rdfFetchBuffer, &outBytesCnt);
            referenceBattleOutRdf->ParseFromArray(rdfFetchBuffer, outBytesCnt);
            
            // Fetch rollback battle rdf
            InputFrameDownsync* delayedIfd = reusedBattle->ifdBuffer.GetByFrameId(delayedIfdId);
            memset(rdfFetchBuffer, 0, sizeof(rdfFetchBuffer));
            outBytesCnt = pbBufferSizeLimit;
            APP_GetRdf(reusedBattle, outerTimerRdfId, rdfFetchBuffer, &outBytesCnt);
            outRdf->ParseFromArray(rdfFetchBuffer, outBytesCnt);
            
        }
    }

    std::cout << "Passed TestCase7: Basic rollback-chasing, another\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   
    APP_DestroyBattle(referenceBattle);
    return true;
}

bool runTestCase8(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest8Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 2048;
    int printIntervalRdfCnt = (1 << 2);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    int newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;
    while (loopRdfCnt > outerTimerRdfId) {
        // Handling TCP packets first, and then UDP packets, the same as C# side behavior.

        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds8, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto p1Ud = BaseBattleCollisionFilter::calcPlayerUserData(p1.join_index());

        auto& npc1 = outerTimerRdf->npcs(0);
        auto& npc1Chd = npc1.chd();
        auto npc1Ud = BaseBattleCollisionFilter::calcNpcUserData(npc1.id());

        auto& npc2 = outerTimerRdf->npcs(1);
        auto& npc2Chd = npc2.chd();
        auto npc2Ud = BaseBattleCollisionFilter::calcNpcUserData(npc2.id());

        bool shouldPrint = false;
        
        if (600 > outerTimerRdfId && 440 <= outerTimerRdfId) {
            //shouldPrint = true;
        }
        
        if (shouldPrint) {
            std::cout << "TestCase8/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud=" << p1Ud << ", hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ")\n\tnpc1Chd ud=" << npc1Ud << ", hp=" << npc1Chd.hp() << ", cs=" << npc1Chd.ch_state() << ", fc=" << npc1Chd.frames_in_ch_state() << ", q=(" << npc1Chd.q_x() << ", " << npc1Chd.q_y() << ", " << npc1Chd.q_z() << ", " << npc1Chd.q_w() << "), pos=(" << npc1Chd.x() << ", " << npc1Chd.y() << ", " << npc1Chd.z() << "), vel=(" << npc1Chd.vel_x() << ", " << npc1Chd.vel_y() << "), ccmd=" << npc1.cached_cue_cmd() << "\n\tnpc2Chd ud=" << npc2Ud << ", hp=" << npc2Chd.hp() << ", cs=" << npc2Chd.ch_state() << ", fc=" << npc2Chd.frames_in_ch_state() << ", q=(" << npc2Chd.q_x() << ", " << npc2Chd.q_y() << ", " << npc2Chd.q_z() << ", " << npc2Chd.q_w() << "), pos=(" << npc2Chd.x() << ", " << npc2Chd.y() << ", " << npc2Chd.z() << "), vel=(" << npc2Chd.vel_x() << ", " << npc2Chd.vel_y() << "), ccmd=" << npc2.cached_cue_cmd() << std::endl;
        }

        if (32 == outerTimerRdfId) {
            // It has landed on "npcVisionHull5" and moving to the right
            JPH_ASSERT(CharacterState::Walking == npc2Chd.ch_state());
            JPH_ASSERT(400 < npc2Chd.y() && 500 >= npc2Chd.y());
            JPH_ASSERT(350 < npc2Chd.x() && 400 > npc2Chd.x());
            JPH_ASSERT(0 < npc2Chd.vel_x());
        } else if (220 == outerTimerRdfId) {
            // Gracing for turnaround
            JPH_ASSERT(CharacterState::Idle1 == npc2Chd.ch_state());
            JPH_ASSERT(0 != npc2.last_fled_rdf_id());
            JPH_ASSERT(400 < npc2Chd.y() && 500 >= npc2Chd.y());
            JPH_ASSERT(400 < npc2Chd.x() && 500 > npc2Chd.x());
        } else if (320 == outerTimerRdfId) {
            // It has turned around on "npcVisionHull5" and moving to the left due to vision reaction of "npcVisionHull3"
            JPH_ASSERT(CharacterState::Walking == npc2Chd.ch_state());
            JPH_ASSERT(400 < npc2Chd.y() && 500 >= npc2Chd.y());
            JPH_ASSERT(350 < npc2Chd.x() && 500 > npc2Chd.x());
            JPH_ASSERT(0 > npc2Chd.vel_x());
        } else if (580 == outerTimerRdfId) {
            // It's proactively jumping towards left onto "npcVisionHull6" and moving to the left
            JPH_ASSERT(CharacterState::InAirIdle1ByJump == npc2Chd.ch_state());
            JPH_ASSERT(0 > npc2Chd.vel_x());
        } else if (610 == outerTimerRdfId) {
            // It has jumped on "npcVisionHull6" and moving to the left
            JPH_ASSERT(CharacterState::Walking == npc2Chd.ch_state());
            JPH_ASSERT(500 < npc2Chd.y() && 520 >= npc2Chd.y());
            JPH_ASSERT(200 < npc2Chd.x() && 350 > npc2Chd.x());
            JPH_ASSERT(0 > npc2Chd.vel_x());
        } else if (855 == outerTimerRdfId) {
            // Still walking but soon to enter grace period due to blocked by "npcVisionHull7"
            JPH_ASSERT(CharacterState::Walking == npc2Chd.ch_state());
            JPH_ASSERT(500 < npc2Chd.y() && 520 >= npc2Chd.y());
            JPH_ASSERT(100 < npc2Chd.x() && 300 > npc2Chd.x());
            JPH_ASSERT(0 > npc2Chd.vel_x());
        } else if (900 == outerTimerRdfId) {
            // Gracing due to blocked by "npcVisionHull7"
            JPH_ASSERT(CharacterState::Idle1 == npc2Chd.ch_state());
            JPH_ASSERT(500 < npc2Chd.y() && 520 >= npc2Chd.y());
            JPH_ASSERT(100 < npc2Chd.x() && 300 > npc2Chd.x());
            JPH_ASSERT(850 < npc2.last_fled_rdf_id());
        } else if (1024 == outerTimerRdfId) {
            // It's still on "npcVisionHull6" but turned to move to the right due to vision reaction of "npcVisionHull7"
            JPH_ASSERT(CharacterState::Walking == npc2Chd.ch_state());
            JPH_ASSERT(500 < npc2Chd.y() && 520 >= npc2Chd.y());
            JPH_ASSERT(100 < npc2Chd.x() && 300 > npc2Chd.x());
            JPH_ASSERT(0 < npc2Chd.vel_x());
        } else if (1300 == outerTimerRdfId) {
            // When standing on the edge of "npcVisionHull6", it should've seen the lower platform  "npcVisionHull5" and decided to move to the right and fall onto "npcVisionHull5"
            JPH_ASSERT(CharacterState::Walking == npc2Chd.ch_state());
            JPH_ASSERT(400 < npc2Chd.y() && 500 >= npc2Chd.y());
            JPH_ASSERT(300 < npc2Chd.x() && 500 > npc2Chd.x());
            JPH_ASSERT(0 < npc2Chd.vel_x());
        } else if (1550 == outerTimerRdfId) {
            // Gracing
            JPH_ASSERT(CharacterState::Idle1 == npc2Chd.ch_state());
            JPH_ASSERT(400 < npc2Chd.y() && 500 >= npc2Chd.y());
            JPH_ASSERT(300 < npc2Chd.x() && 500 > npc2Chd.x());
            JPH_ASSERT(1450 < npc2.last_fled_rdf_id());
        } else if (1800 == outerTimerRdfId) {
            // Again it has turned around on "npcVisionHull5" and moving to the left due to vision reaction of "npcVisionHull3"
            JPH_ASSERT(CharacterState::Walking == npc2Chd.ch_state());
            JPH_ASSERT(400 < npc2Chd.y() && 500 >= npc2Chd.y());
            JPH_ASSERT(300 < npc2Chd.x() && 500 > npc2Chd.x());
            JPH_ASSERT(0 > npc2Chd.vel_x());
        }
        
        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase8: Basic npc vision\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

bool runTestCase9(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest9Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 4);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    int newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;
    float initTrapY = 1500;
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;

        // Handling TCP packets first, and then UDP packets, the same as C# side behavior.
        
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds9, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto& tp1 = outerTimerRdf->dynamic_traps(0);

        if (0 <= outerTimerRdfId && outerTimerRdfId <= 250) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase9/outerTimerRdfId=" << outerTimerRdfId << "\n\ttp1 pos=(" << tp1.x() << ", " << tp1.y() << "," << tp1.z() << "), dir=(" << tp1.q_x() << ", " << tp1.q_y() << ", " << tp1.q_z() << ", " << tp1.q_w() << "), vel=(" << tp1.vel_x() << ", " << tp1.vel_y() << ", " << tp1.vel_z() << ")" << std::endl;
        }

        if (50 <= outerTimerRdfId && outerTimerRdfId <= 100) {
            JPH_ASSERT(0 < tp1.x() && tp1.x() < 500);
            JPH_ASSERT(initTrapY == tp1.y());
        } else if (231 <= outerTimerRdfId && outerTimerRdfId < 248) {
            int p1Expectedfc = outerTimerRdfId - 231;
            const Skill* skill = nullptr;
            const BulletConfig* bulletConfig = nullptr;
            uint32_t p1ChdActiveSkillId = p1Chd.active_skill_id();
            int p1ChdActiveSkillHit = p1Chd.active_skill_hit();
            reusedBattle->FindBulletConfig(p1ChdActiveSkillId, p1ChdActiveSkillHit, skill, bulletConfig, globalConfigConsts->skill_configs());
            JPH_ASSERT(nullptr != skill && nullptr != bulletConfig);
            int p1ExpectedFramesToRecover = skill->recovery_frames() - (p1Expectedfc);
            JPH_ASSERT(CharacterState::Atk1 == p1Chd.ch_state());
            JPH_ASSERT(p1Expectedfc == p1Chd.frames_in_ch_state());
            JPH_ASSERT(p1ExpectedFramesToRecover == p1Chd.frames_to_recover());
            JPH_ASSERT(500 <= tp1.x());
            JPH_ASSERT(initTrapY == tp1.y());
        } else if (248 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Idle1 == p1Chd.ch_state());
        } else if (303 < outerTimerRdfId && outerTimerRdfId <= 420) {
            JPH_ASSERT(0 < tp1.x() && tp1.x() < 501);
            JPH_ASSERT(initTrapY == tp1.y());
        } else if (outerTimerRdfId <= 1000) {
            JPH_ASSERT(initTrapY == tp1.y());
        }

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase9: Slider Trap\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

bool runTestCase10(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest10Data(initializerMapData, hulls, theAllocator);
    reusedBattle->SetFrameLogEnabled(true);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 4);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    int newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;
    auto& frameLogBuffer = reusedBattle->frameLogBuffer;

    while (loopRdfCnt > outerTimerRdfId) {
        // Handling TCP packets first, and then UDP packets, the same as C# side behavior.
        if (incomingDownsyncSnapshots10.count(outerTimerRdfId)) {
            DownsyncSnapshot* srvDownsyncSnapshot = incomingDownsyncSnapshots10[outerTimerRdfId];
            int outPostTimerRdfEvictedCnt = 0, outPostTimerRdfDelayedIfdEvictedCnt = 0;
            bool applied = reusedBattle->OnDownsyncSnapshotReceived(srvDownsyncSnapshot, &outPostTimerRdfEvictedCnt, &outPostTimerRdfDelayedIfdEvictedCnt, &newChaserRdfId, &newLcacIfdId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            if (308 == outerTimerRdfId) {
                JPH_ASSERT(306 == reusedBattle->chaserRdfId);
                int toTestIfdId = BaseBattle::ConvertToDelayedInputFrameId(outerTimerRdfId);
                JPH_ASSERT(76 == toTestIfdId);
                InputFrameDownsync* toTestIfd = reusedBattle->ifdBuffer.GetByFrameId(toTestIfdId);
                JPH_ASSERT(nullptr != toTestIfd);
                JPH_ASSERT(3 == toTestIfd->confirmed_list());

                FrameLog* frameLogToTest1 = frameLogBuffer.GetByFrameId(11);
                JPH_ASSERT(3 == frameLogToTest1->used_ifd_confirmed_list());
                FrameLog* frameLogToTest2 = frameLogBuffer.GetByFrameId(15);
                JPH_ASSERT(0 == frameLogToTest2->used_ifd_confirmed_list());
            }
        }
        if (incomingUpsyncSnapshotReqs10.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs10[outerTimerRdfId]; 
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            auto peerJoinIndex = req->join_index();
            bool applied = reusedBattle->OnUpsyncSnapshotReceived(peerJoinIndex, peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            if (269 == outerTimerRdfId) {
                JPH_ASSERT(269 == reusedBattle->chaserRdfId);
                int toTestIfdId = 75;
                InputFrameDownsync* toTestIfd = reusedBattle->ifdBuffer.GetByFrameId(toTestIfdId);
                JPH_ASSERT(nullptr != toTestIfd);
                uint32_t peerJoinIndex = 2;
                uint64_t peerJoinIndexMask = BaseBattle::CalcJoinIndexMask(peerJoinIndex);
                JPH_ASSERT(0 == toTestIfd->confirmed_list());
                JPH_ASSERT(0 < (toTestIfd->udp_confirmed_list() & peerJoinIndexMask));
            }
        }
        
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds10, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase10: Regular DownsyncSnapshot and UpsyncSnapshot mixed handling\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   
    return true;
}

bool runTestCase11(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    bool doCompareWithRollback = true; 

    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest11Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    FrontendBattle* referenceBattle = static_cast<FrontendBattle*>(FRONTEND_CreateBattle(512, true));
    referenceBattle->SetFrameLogEnabled(true);
    referenceBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0, newReferenceBattleUdpLcacIfdId = -1;
    int referenceBattleChaserRdfId = -1, referenceBattleChaserRdfIdLowerBound = -1, referenceBattleOldLcacIfdId = -1, referenceBattleNewLcacIfdId = -1, referenceBattleMaxPlayerInputFrontId = 0, referenceBattleMinPlayerInputFrontId = 0;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    jtshared::RenderFrame* referenceBattleOutRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        if (incomingUpsyncSnapshotReqs11Intime.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs11Intime[outerTimerRdfId];
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            referenceBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newReferenceBattleChaserRdfId, &newReferenceBattleUdpLcacIfdId, &referenceBattleMaxPlayerInputFrontId, &referenceBattleMinPlayerInputFrontId);
        }

        if (doCompareWithRollback) {
            if (incomingUpsyncSnapshotReqs11Rollback.count(outerTimerRdfId)) {
                auto req = incomingUpsyncSnapshotReqs11Rollback[outerTimerRdfId];
                auto peerUpsyncSnapshot = req->upsync_snapshot();
                reusedBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            }
        }

        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds11, outerTimerRdfId);
        bool referenceBattleCmdInjected = FRONTEND_UpsertSelfCmd(referenceBattle, inSingleInput, &newReferenceBattleChaserRdfId);
        if (!referenceBattleCmdInjected) {
            std::cerr << "Failed to inject cmd to referenceBattle for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        int referenceBattleChaserRdfIdEd = outerTimerRdfId;
        FRONTEND_ChaseRolledBackRdfs(referenceBattle, &newReferenceBattleChaserRdfId, true);
        FRONTEND_Step(referenceBattle);
        
        if (doCompareWithRollback) {
            bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
            if (!cmdInjected) {
                std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
                exit(1);
            }

            bool shouldPrint = false;
            int chaserRdfIdEd = outerTimerRdfId;

            FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
            FRONTEND_Step(reusedBattle);

            auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
            auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
            StepResult*  challengingStepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId); 
            JPH_ASSERT(nullptr != challengingStepResult);

            const PlayerCharacterDownsync& referencedP1 = referencedRdf->players(0);
            const CharacterDownsync& p1Chd = referencedP1.chd();
            const PlayerCharacterDownsync& referencedP2 = referencedRdf->players(1);
            const CharacterDownsync& p2Chd = referencedP2.chd();
            const NpcCharacterDownsync& referencedNpc1 = referencedRdf->npcs(0);
            const CharacterDownsync& npc1Chd = referencedNpc1.chd();

            if (loopRdfCnt < outerTimerRdfId + 10) {
                
                //shouldPrint = true;

                BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
            } else if (280 == outerTimerRdfId) {
                int firstToBeConsistentRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(0);
                int lastToBeConsistentRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(4) + 1;
                for (int recRdfId = firstToBeConsistentRdfId; recRdfId <= lastToBeConsistentRdfId; recRdfId++) {
                    auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(recRdfId);
                    auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(recRdfId);
                    BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
                }
            } else if (400 == outerTimerRdfId) {
                int firstToBeConsistentRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(4);
                int lastToBeConsistentRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(32) + 1;
                for (int recRdfId = firstToBeConsistentRdfId; recRdfId <= lastToBeConsistentRdfId; recRdfId++) {
                    auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(recRdfId);
                    auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(recRdfId);
                    BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
                }
            } else if (480 == outerTimerRdfId) {
                int firstToBeConsistentRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(17);
                int lastToBeConsistentRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(60) + 1;
                for (int recRdfId = firstToBeConsistentRdfId; recRdfId <= lastToBeConsistentRdfId; recRdfId++) {
                    auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(recRdfId);
                    auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(recRdfId);
                    BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
                }
            }

            if (shouldPrint) {
                std::cout << "TestCase11/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ")\n\tp2Chd cs=" << p2Chd.ch_state() << ", fc=" << p2Chd.frames_in_ch_state() << ", dir=(" << p2Chd.q_x() << ", " << p2Chd.q_y() << ", " << p2Chd.q_z() << ", " << p2Chd.q_w() << "), pos=(" << p2Chd.x() << ", " << p2Chd.y() << "), vel=(" << p2Chd.vel_x() << ", " << p2Chd.vel_y() << ")\n\tnpc1Chd cs=" << npc1Chd.ch_state() << ", fc=" << npc1Chd.frames_in_ch_state() << ", dir=(" << npc1Chd.q_x() << ", " << npc1Chd.q_y() << ", " << npc1Chd.q_z() << ", " << npc1Chd.q_w() << "), pos=(" << npc1Chd.x() << ", " << npc1Chd.y() << "), vel=(" << npc1Chd.vel_x() << ", " << npc1Chd.vel_y() << ")" << std::endl;
            }
        }
        outerTimerRdfId++;
       
    }

    std::cout << "Passed TestCase11: Rollback-chasing with character soft-pushback\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   
    APP_DestroyBattle(referenceBattle);
    return true;
}

bool runTestCase12(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest12Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 512;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        if (incomingUpsyncSnapshotReqs12Intime.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs12Intime[outerTimerRdfId];
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            reusedBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            //shouldPrint = true;
        }

        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds12, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase12/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }

        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto& p2 = outerTimerRdf->players(1);
        auto& p2Chd = p2.chd();
        
        if (0 <= outerTimerRdfId && outerTimerRdfId <= 300) {    
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase12/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ", " << p1Chd.vel_z() << ")\n\tp2Chd hp=" << p2Chd.hp() << ", cs=" << p2Chd.ch_state() << ", fc=" << p2Chd.frames_in_ch_state() << ", q=(" << p2Chd.q_x() << ", " << p2Chd.q_y() << ", " << p2Chd.q_z() << ", " << p2Chd.q_w() << "), pos=(" << p2Chd.x() << ", " << p2Chd.y() << ", " << p2Chd.z() << "), vel=(" << p2Chd.vel_x() << ", " << p2Chd.vel_y() << ", " << p2Chd.vel_z() << ")" << std::endl;
        }

        if (140 == outerTimerRdfId) {
            JPH_ASSERT(0 >= p2Chd.hp());
            JPH_ASSERT(CharacterState::Dying == p2Chd.ch_state());
            JPH_ASSERT(1 == p2.beaten_cnt());
            JPH_ASSERT(1 == p1.beats_cnt());
            JPH_ASSERT(0 == p1.beaten_cnt());
        } else if (295 == outerTimerRdfId) {
            JPH_ASSERT(0 < p2Chd.hp());
            JPH_ASSERT(CharacterState::Idle1 == p2Chd.ch_state());
            JPH_ASSERT(1 == p2.beaten_cnt());
        }

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase12: Rapid firing and fallen death\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   
    return true;
}

bool runTestCase13(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest13Data(initializerMapData, hulls, theAllocator);
    seedAirMobilityClaims(initializerMapData, /*airJump=*/false, /*airDash=*/true);  // spends one air dash
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds13, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase13/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto& p2 = outerTimerRdf->players(1);
        auto& p2Chd = p2.chd();
        
        auto& npc1 = outerTimerRdf->npcs(0);
        auto& npc1Chd = npc1.chd();

        if (100 <= outerTimerRdfId && outerTimerRdfId <= 160) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase13/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ", " << p1Chd.vel_z() << ")\n\tp2Chd hp=" << p2Chd.hp() << ", cs=" << p2Chd.ch_state() << ", fc=" << p2Chd.frames_in_ch_state() << ", q=(" << p2Chd.q_x() << ", " << p2Chd.q_y() << ", " << p2Chd.q_z() << ", " << p2Chd.q_w() << "), pos=(" << p2Chd.x() << ", " << p2Chd.y() << ", " << p2Chd.z() << "), vel=(" << p2Chd.vel_x() << ", " << p2Chd.vel_y() << ", " << p2Chd.vel_z() << ")" << std::endl;
        }

        if (63 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Atk1 == p1Chd.ch_state());
            JPH_ASSERT(0 == p1Chd.frames_in_ch_state());
        } else if (70 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Atked1 == npc1Chd.ch_state());
            //JPH_ASSERT(0 < npc1Chd.bir_count());
        } else if (103 <= outerTimerRdfId && outerTimerRdfId < 124) {
            JPH_ASSERT(CharacterState::Sliding == p1Chd.ch_state());
            int expectedFc = outerTimerRdfId-103;
            JPH_ASSERT(p1Chd.frames_in_ch_state() == expectedFc);
        } else if (124 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Idle1 == p1Chd.ch_state());
        } else if (247 <= outerTimerRdfId && outerTimerRdfId < 268) {
            JPH_ASSERT(CharacterState::InAirDashing == p1Chd.ch_state());
            int expectedFc = outerTimerRdfId-247;
            JPH_ASSERT(p1Chd.frames_in_ch_state() == expectedFc);
            // The air dash paid its "Skill.air_dash_quota_delta" (1) from the default quota of 1, i.e. the cost is declared by the skill
            // rather than hardcoded on the "InAirDashing" state.
            JPH_ASSERT(0 == p1Chd.remaining_air_dash_quota());
        } else if (268 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::InAirIdle1NoJump == p1Chd.ch_state());
        } else if (1023 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::OnWallIdle1 == p1Chd.ch_state());
        }

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase13: BladeGirl skill\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   

    return true;
}

bool runTestCase14(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest14Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1096;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;

    CharacterState p2OldChState = CharacterState::Dimmed;
    int p2BlownUpByChargedCannonRdfId = 0, p2LayDownRdfId = 0, p2GetUpRdfId = 0, p2GetUpToIdleRdfId = 0;

    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        if (incomingUpsyncSnapshotReqs14Intime.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs14Intime[outerTimerRdfId];
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            reusedBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
        }

        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds14, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase14/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        StepResult*  outStepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId); 
        JPH_ASSERT(nullptr != outStepResult);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto& p2 = outerTimerRdf->players(1);
        auto& p2Chd = p2.chd();

        if (BlownUp1 == p2Chd.ch_state() && 0 == p2Chd.frames_in_ch_state()) {
            p2BlownUpByChargedCannonRdfId = outerTimerRdfId;
        }

        if (LayDown1 == p2Chd.ch_state() && 0 == p2Chd.frames_in_ch_state()) {
            p2LayDownRdfId = outerTimerRdfId;
        }

        if (GetUp1 == p2Chd.ch_state() && 0 == p2Chd.frames_in_ch_state()) {
            p2GetUpRdfId = outerTimerRdfId;
        }

        if (GetUp1 == p2OldChState && Idle1 == p2Chd.ch_state() && 0 == p2Chd.frames_in_ch_state()) {
            p2GetUpToIdleRdfId = outerTimerRdfId;
        }
        
        auto& npc1 = outerTimerRdf->npcs(0);
        auto& npc1Chd = npc1.chd();

        int bulletCount = outerTimerRdf->bullet_count();

        if (550 <= outerTimerRdfId && outerTimerRdfId < 650) {
            //shouldPrint = true;
        }

        if (900 <= outerTimerRdfId && outerTimerRdfId < 1024) {
            //shouldPrint = true;
        }
        
        if (shouldPrint) {
            std::cout << "TestCase14/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), btn_b_holding_rdf_cnt=" << p1Chd.btn_b_holding_rdf_cnt() << "\n\tp2Chd hp=" << p2Chd.hp() << ", cs=" << p2Chd.ch_state() << ", fc=" << p2Chd.frames_in_ch_state() << ", q=(" << p2Chd.q_x() << ", " << p2Chd.q_y() << ", " << p2Chd.q_z() << ", " << p2Chd.q_w() << "), pos=(" << p2Chd.x() << ", " << p2Chd.y() << "), vel=(" << p2Chd.vel_x() << ", " << p2Chd.vel_y() << ")\n\tnpc1Chd hp=" << npc1Chd.hp() << ", cs=" << npc1Chd.ch_state() << ", fc=" << npc1Chd.frames_in_ch_state() << ", q=(" << npc1Chd.q_x() << ", " << npc1Chd.q_y() << ", " << npc1Chd.q_z() << ", " << npc1Chd.q_w() << "), pos=(" << npc1Chd.x() << ", " << npc1Chd.y() << "), vel=(" << npc1Chd.vel_x() << ", " << npc1Chd.vel_y() << ")" << std::endl;
        }

        if (70 <= outerTimerRdfId && outerTimerRdfId <= 90) {
            if (71 == outerTimerRdfId) {
                JPH_ASSERT(CharacterState::Atk1 == p1Chd.ch_state());
                JPH_ASSERT(0 == p1Chd.frames_in_ch_state());
            } else if (90 == outerTimerRdfId) {
                JPH_ASSERT(140 == p2Chd.hp());
            }
        } else if (110 < outerTimerRdfId && outerTimerRdfId <= 190) {
            JPH_ASSERT(150 == npc1Chd.hp());
            if (183 == outerTimerRdfId) {
                JPH_ASSERT(CharacterState::Atk1 == p1Chd.ch_state());
                JPH_ASSERT(0 == p1Chd.frames_in_ch_state());
            }
        } else if (800 == outerTimerRdfId) {
            JPH_ASSERT(globalPrimitiveConsts->btn_b_holding_rdf_cnt_threshold_2() <= p1Chd.btn_b_holding_rdf_cnt());
            JPH_ASSERT(0 < outStepResult->aiming_ray_count());
        } else if (803 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Sliding == p1Chd.ch_state());
        } else if (947 == outerTimerRdfId) {
            JPH_ASSERT(137 == p1Chd.active_skill_id());
            JPH_ASSERT(1 == p1Chd.active_skill_hit());
            JPH_ASSERT(1 == bulletCount);
            auto& bl1 = outerTimerRdf->bullets(0);
            JPH_ASSERT(BulletState::StartUp == bl1.bl_state());
        } else if (p2BlownUpByChargedCannonRdfId == outerTimerRdfId) {
            auto& bl1 = outerTimerRdf->bullets(0);
            JPH_ASSERT(BulletState::Vanishing == bl1.bl_state());
            JPH_ASSERT(CharacterState::BlownUp1 == p2Chd.ch_state());
            JPH_ASSERT(0 < p2Chd.vel_y());
        } else if (p2LayDownRdfId == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::LayDown1 == p2Chd.ch_state());
        } else if (p2GetUpRdfId == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::GetUp1 == p2Chd.ch_state());
        } else if (p2GetUpToIdleRdfId == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Idle1 == p2Chd.ch_state());
        }

        p2OldChState = p2Chd.ch_state();
        outerTimerRdfId++;
    }

    JPH_ASSERT(0 != p2BlownUpByChargedCannonRdfId);
    JPH_ASSERT(0 != p2LayDownRdfId);
    JPH_ASSERT(0 != p2GetUpRdfId);
    JPH_ASSERT(0 != p2GetUpToIdleRdfId);

    std::cout << "Passed TestCase14: BountyHunter skill\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   

    return true;
}

bool runTestCase15(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest15Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds15, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase15/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        StepResult* stepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);

        auto& tr1 = outerTimerRdf->triggers(0);

        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        
        auto& npc1 = outerTimerRdf->npcs(0);
        auto& npc1Chd = npc1.chd();

        auto& npc2 = outerTimerRdf->npcs(1);
        auto& npc2Chd = npc2.chd();

        auto& bl1 = outerTimerRdf->bullets(0);

        if (1 == outerTimerRdfId) {
            JPH_ASSERT(3 == tr1.sub_cycle_mask_to_fulfill());
            JPH_ASSERT(1 == npc1.publishing_mask_upon_exhausted());
            JPH_ASSERT(2 == npc2.publishing_mask_upon_exhausted());
            JPH_ASSERT(42 == npc1.publishing_to_trigger_id_upon_exhausted());
        } 

        if (71 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Atk1 == p1Chd.ch_state());
            JPH_ASSERT(0 == p1Chd.frames_in_ch_state());
        }

        if (82 == outerTimerRdfId) {
            // 80 kill credit + 5 pressure credit (one landed hit) = 85, below the 100 quota threshold.
            JPH_ASSERT(0 == p1Chd.super_atk_gauge().quota());
            JPH_ASSERT(85 == p1Chd.super_atk_gauge().gauge_charged());
        }

        if (100 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Dying == npc1Chd.ch_state());
            JPH_ASSERT(1 == p1.beats_cnt());
            JPH_ASSERT(0 == p1.beaten_cnt());
        }

        if (182 == outerTimerRdfId) {
            JPH_ASSERT(0 == stepResult->fulfilled_triggers_cnt());
        }

        if (199 == outerTimerRdfId) {
            // 85 from the first kill, then 60 kill credit + 5 pressure (one hit) = 150 -> quota 1, charged 50.
            JPH_ASSERT(1 == p1Chd.super_atk_gauge().quota());
            JPH_ASSERT(50 == p1Chd.super_atk_gauge().gauge_charged());
        }

        if (300 == outerTimerRdfId) {
            JPH_ASSERT(1 == stepResult->fulfilled_triggers_cnt());
            auto& fulfilledTr1 = stepResult->fulfilled_triggers(0);
            JPH_ASSERT(globalPrimitiveConsts->trts().victory() == fulfilledTr1.trt());
        }

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase15: Victory trigger by killing NPC\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   

    return true;
}

bool runTestCase16(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest16Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 4);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    int newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;

        // Handling TCP packets first, and then UDP packets, the same as C# side behavior.

        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds16, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto& tp1 = outerTimerRdf->dynamic_traps(0);

        if (100 < outerTimerRdfId && outerTimerRdfId < 150) {
            JPH_ASSERT(-70 < tp1.x() && tp1.x() < -40);
            JPH_ASSERT(0 > tp1.vel_x() && 0 > tp1.vel_y() && 0 == tp1.vel_z());
            //shouldPrint = true;
        } else if (205 < outerTimerRdfId && outerTimerRdfId <= 210) {
            JPH_ASSERT(-81 < tp1.x() && tp1.x() < -79);
            JPH_ASSERT(0 == tp1.vel_x() && 0 == tp1.vel_y() && 0 == tp1.vel_z());
            //shouldPrint = true;
        } else if (490 < outerTimerRdfId && outerTimerRdfId < 520) {
            JPH_ASSERT(30 < tp1.x() && tp1.x() < 50);
            JPH_ASSERT(0 < tp1.vel_x() && 0 < tp1.vel_y() && 0 == tp1.vel_z());
            //shouldPrint = true;
        } else if (700 < outerTimerRdfId && outerTimerRdfId < 750) {
            JPH_ASSERT(20 < tp1.x() && tp1.x() < 50);
            JPH_ASSERT(0 > tp1.vel_x() && 0 > tp1.vel_y() && 0 == tp1.vel_z());
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase16/outerTimerRdfId=" << outerTimerRdfId << "\n\ttp1 pos=(" << tp1.x() << ", " << tp1.y() << "," << tp1.z() << "), dir=(" << tp1.q_x() << ", " << tp1.q_y() << ", " << tp1.q_z() << ", " << tp1.q_w() << "), vel=(" << tp1.vel_x() << ", " << tp1.vel_y() << ", " << tp1.vel_z() << ")" << std::endl;
        }

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase16: Skewed Slider Trap\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

bool runTestCase17(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest17Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 4);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    int newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;

    float tpYTolerance = .5f;
    float minTp1Y = 105.0f - tpYTolerance, maxTp1Y = 105.0f + tpYTolerance;
    float minTp2Y = 128.0f - tpYTolerance, maxTp2Y = 128.0f + tpYTolerance;

    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;

        // Handling TCP packets first, and then UDP packets, the same as C# side behavior.
        
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds17, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto& tp1 = outerTimerRdf->dynamic_traps(0);        
        auto& tp2 = outerTimerRdf->dynamic_traps(1);

        if (30 < outerTimerRdfId && outerTimerRdfId < 64) {
            //shouldPrint = true;
        }

        if (540 < outerTimerRdfId && outerTimerRdfId < 700) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase17/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1 inSingleInput=" << inSingleInput << ", pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", "  << p1Chd.vel_y() << "), cs=" << (int)p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", groundUd=" << p1Chd.ground_ud() << ", groundVel=(" << p1Chd.ground_vel_x() << ", " << p1Chd.ground_vel_y() << ")\n\ttrap1, pos=(" << tp1.x() << ", " << tp1.y() << "), q=(" << tp1.q_x() << ", " << tp1.q_y() << ", " << tp1.q_z() << ", " << tp1.q_w() << "), vel=(" << tp1.vel_x() << ", " << tp1.vel_y() << "), trapState=" << (int)tp1.trap_state() << ", framesInTrapState=" << tp1.frames_in_trap_state() << ", ud=" << APP_CalcTrapUserData(tp1.id()) << "\n\ttrap2, pos=(" << tp2.x() << ", " << tp2.y() << "), q=(" << tp2.q_x() << ", " << tp2.q_y() << ", " << tp2.q_z() << ", " << tp2.q_w() << "), vel=(" << tp2.vel_x() << ", " << tp2.vel_y() << "), trapState=" << (int)tp2.trap_state() << ", framesInTrapState=" << tp2.frames_in_trap_state() << ", ud=" << APP_CalcTrapUserData(tp2.id()) << std::endl;
        }

        if (10 < outerTimerRdfId && outerTimerRdfId < 24) {
            JPH_ASSERT(minTp1Y < tp1.y() && tp1.y() < maxTp1Y);
            JPH_ASSERT(0 > tp1.x() && -300 < tp1.x());
        } else if (32 == outerTimerRdfId) {
            JPH_ASSERT(p1Chd.ground_ud() == APP_CalcTrapUserData(tp1.id()));
            JPH_ASSERT(!BaseBattle::IsLengthNearZero(p1Chd.ground_vel_x()));
            JPH_ASSERT(0 < p1Chd.vel_x() * p1Chd.ground_vel_x());
        } else if (40 == outerTimerRdfId) {
            JPH_ASSERT(p1Chd.ground_ud() == APP_CalcTrapUserData(tp1.id()));
            JPH_ASSERT(!BaseBattle::IsLengthNearZero(p1Chd.ground_vel_x()));
            auto p1VelXWrtGround = p1Chd.vel_x() - p1Chd.ground_vel_x();
            JPH_ASSERT(!BaseBattle::IsLengthNearZero(p1VelXWrtGround) && 0 < p1VelXWrtGround);
            JPH_ASSERT(0 > p1VelXWrtGround * p1Chd.ground_vel_x());
        } else if (150 <= outerTimerRdfId && outerTimerRdfId <= 248) {
            JPH_ASSERT(minTp1Y < tp1.y() && tp1.y() < maxTp1Y);
        } else if (303 < outerTimerRdfId && outerTimerRdfId <= 420) {
            JPH_ASSERT(minTp1Y < tp1.y() && tp1.y() < maxTp1Y);
        } else if (550 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Idle1 == p1Chd.ch_state());
            JPH_ASSERT(minTp2Y < tp2.y() && tp2.y() < maxTp2Y);
        } else {
            JPH_ASSERT(minTp1Y < tp1.y() && tp1.y() < maxTp1Y);
        }
        
        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase17: Slider Trap and character interaction\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

bool runTestCase18(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    bool doCompareWithRollback = true; 
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest18Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    FrontendBattle* referenceBattle = static_cast<FrontendBattle*>(FRONTEND_CreateBattle(512, true));
    referenceBattle->SetFrameLogEnabled(true);
    referenceBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;
    int referenceBattleChaserRdfId = -1, referenceBattleChaserRdfIdLowerBound = -1, referenceBattleOldLcacIfdId = -1, referenceBattleNewLcacIfdId = -1, referenceBattleMaxPlayerInputFrontId = 0, referenceBattleMinPlayerInputFrontId = 0;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    jtshared::RenderFrame* referenceBattleOutRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        if (incomingUpsyncSnapshotReqs18Intime.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs18Intime[outerTimerRdfId];
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            referenceBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newReferenceBattleChaserRdfId, &newUdpLcacIfdId, &referenceBattleMaxPlayerInputFrontId, &referenceBattleMinPlayerInputFrontId);
        }

        if (doCompareWithRollback) {
            if (incomingUpsyncSnapshotReqs18Rollback.count(outerTimerRdfId)) {
                auto req = incomingUpsyncSnapshotReqs18Rollback[outerTimerRdfId];
                auto peerUpsyncSnapshot = req->upsync_snapshot();
                reusedBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            }
        }

        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds18, outerTimerRdfId);
        bool referenceBattleCmdInjected = FRONTEND_UpsertSelfCmd(referenceBattle, inSingleInput, &newReferenceBattleChaserRdfId);
        if (!referenceBattleCmdInjected) {
            std::cerr << "Failed to inject cmd to referenceBattle for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        int referenceBattleChaserRdfIdEd = outerTimerRdfId;
        FRONTEND_ChaseRolledBackRdfs(referenceBattle, &newReferenceBattleChaserRdfId, true);
        FRONTEND_Step(referenceBattle);
        
        if (doCompareWithRollback) {
            bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
            if (!cmdInjected) {
                std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
                exit(1);
            }

            bool shouldPrint = false;
            int chaserRdfIdEd = outerTimerRdfId;

            FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
            FRONTEND_Step(reusedBattle);

            auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
            auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);

            const PlayerCharacterDownsync& referencedP1 = referencedRdf->players(0);
            const CharacterDownsync& p1Chd = referencedP1.chd();
            const PlayerCharacterDownsync& referencedP2 = referencedRdf->players(1);
            const CharacterDownsync& p2Chd = referencedP2.chd();
            const NpcCharacterDownsync& referencedNpc1 = referencedRdf->npcs(0);
            const CharacterDownsync& npc1Chd = referencedNpc1.chd();
            const Trap& referencedTrap1 = referencedRdf->dynamic_traps(0);
            const Trap& referencedTrap2 = referencedRdf->dynamic_traps(1);

            if (loopRdfCnt < outerTimerRdfId + 10) {
                //shouldPrint = true;
                BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
            } else if (280 == outerTimerRdfId) {
                int firstToBeConsistentRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(0);
                int lastToBeConsistentRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(4) + 1;
                for (int recRdfId = firstToBeConsistentRdfId; recRdfId <= lastToBeConsistentRdfId; recRdfId++) {
                    auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(recRdfId);
                    auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(recRdfId);
                    BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
                }
                //shouldPrint = true;
            } else if (400 == outerTimerRdfId) {
                int firstToBeConsistentRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(4);
                int lastToBeConsistentRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(32) + 1;
                for (int recRdfId = firstToBeConsistentRdfId; recRdfId <= lastToBeConsistentRdfId; recRdfId++) {
                    auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(recRdfId);
                    auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(recRdfId);
                    BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
                }
                //shouldPrint = true;
            } else if (480 == outerTimerRdfId) {
                int firstToBeConsistentRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(17);
                int lastToBeConsistentRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(60) + 1;
                for (int recRdfId = firstToBeConsistentRdfId; recRdfId <= lastToBeConsistentRdfId; recRdfId++) {
                    auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(recRdfId);
                    auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(recRdfId);
                    BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
                }
                //shouldPrint = true;
            }
        
            if (shouldPrint) {
                std::cout << "TestCase18/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ")\n\tp2Chd hp=" << p2Chd.hp() << ", cs=" << p2Chd.ch_state() << ", fc=" << p2Chd.frames_in_ch_state() << ", dir=(" << p2Chd.q_x() << ", " << p2Chd.q_y() << ", " << p2Chd.q_z() << ", " << p2Chd.q_w() << "), pos=(" << p2Chd.x() << ", " << p2Chd.y() << "), vel=(" << p2Chd.vel_x() << ", " << p2Chd.vel_y() << ")\n\tnpc1Chd hp=" << npc1Chd.hp() << ", cs=" << npc1Chd.ch_state() << ", fc=" << npc1Chd.frames_in_ch_state() << ", dir=(" << npc1Chd.q_x() << ", " << npc1Chd.q_y() << ", " << npc1Chd.q_z() << ", " << npc1Chd.q_w() << "), pos=(" << npc1Chd.x() << ", " << npc1Chd.y() << "), vel=(" << npc1Chd.vel_x() << ", " << npc1Chd.vel_y() << ")\n\ttrap1 pos=(" << referencedTrap1.x() << ", " << referencedTrap1.vel_y() << "), vel=(" << referencedTrap1.vel_x() << ", " << referencedTrap1.y() << ")\n\ttrap2 pos=(" << referencedTrap2.x() << ", " << referencedTrap2.y() << "), vel=(" << referencedTrap2.vel_x() << ", " << referencedTrap2.vel_y() << ")" << std::endl;
            }
        }
        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase18: Rollback-chasing with dynamic traps\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   
    APP_DestroyBattle(referenceBattle);
    return true;
}

bool runTestCase19(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest19Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 2);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    int newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;
    while (loopRdfCnt > outerTimerRdfId) {
        // Handling TCP packets first, and then UDP packets, the same as C# side behavior.

        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds19, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto p1Ud = BaseBattleCollisionFilter::calcPlayerUserData(p1.join_index());

        bool shouldPrint = false;
        
        if (400 < outerTimerRdfId && loopRdfCnt >= outerTimerRdfId) {
            //shouldPrint = true;
        }
        
        if (shouldPrint) {
            std::cout << "TestCase19/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud=" << p1Ud << ", hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), groundUd=" << p1Chd.ground_ud() << std::endl;
        }
        
        if (140 == outerTimerRdfId) {
            JPH_ASSERT(166 > p1Chd.y() && 165 < p1Chd.y());
            JPH_ASSERT(2 == p1Chd.ground_ud());
        } else if (200 == outerTimerRdfId) {
            JPH_ASSERT(100 > p1Chd.y() && 99 < p1Chd.y());
            JPH_ASSERT(1 == p1Chd.ground_ud());
        } else if (440 == outerTimerRdfId) {
            JPH_ASSERT(166 > p1Chd.y() && 165 < p1Chd.y());
            JPH_ASSERT(2 == p1Chd.ground_ud());
        }

        if (430 <= outerTimerRdfId && outerTimerRdfId <= 510) {
            JPH_ASSERT(0 != p1Chd.ground_ud());
        }

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase19: Basic slip jump\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

bool runTestCase20(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest20Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 512;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    bool victoryTriggered = false;
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds20, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase20/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);

        auto& tr1 = outerTimerRdf->triggers(0);
        auto& tr2 = outerTimerRdf->triggers(1);
        auto& tr3 = outerTimerRdf->triggers(2);

        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto p1Ud = APP_CalcPlayerUserData(p1.join_index());

        auto* stepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);

        if (180 > outerTimerRdfId) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase20/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud=" << p1Ud << ", hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ")" << ", stepResult fulfilled_triggers_size=" << stepResult->fulfilled_triggers_cnt() << std::endl;
        }

        if (1 == outerTimerRdfId) {
            JPH_ASSERT(2 == tr1.topo_lv());
            JPH_ASSERT(3 == tr2.topo_lv());
            JPH_ASSERT(1 == tr3.topo_lv());
        } else if (18 == outerTimerRdfId) {
            JPH_ASSERT(1 == stepResult->fulfilled_triggers_cnt());
            JPH_ASSERT(42 == stepResult->fulfilled_triggers(0).id());
        } else if (19 == outerTimerRdfId) {
            JPH_ASSERT(1 == stepResult->fulfilled_triggers_cnt());
            JPH_ASSERT(43 == stepResult->fulfilled_triggers(0).id());
        } else if (50 == outerTimerRdfId) {
            JPH_ASSERT(1 == outerTimerRdf->npc_count());
        } else if (108 == outerTimerRdfId) {
            JPH_ASSERT(2 == outerTimerRdf->npc_count());
        } else if (249 == outerTimerRdfId) {
            JPH_ASSERT(0 == outerTimerRdf->npc_count());
            if (TriggerState::TrReady == tr2.state() || TriggerState::TrExhaustedYetListening == tr2.state()) {
                JPH_ASSERT(1 == tr2.main_cycle_mask_to_fulfill());
            } else {
                JPH_ASSERT(0 == tr2.main_cycle_mask_to_fulfill());
            }
        } else if (250 <= outerTimerRdfId) {
            if (1 == stepResult->fulfilled_triggers_cnt()) {
                victoryTriggered = true;
                auto fulfilledTrigger = stepResult->fulfilled_triggers(0);
                JPH_ASSERT(44 == fulfilledTrigger.id());
                JPH_ASSERT(0 == tr3.quota());
                JPH_ASSERT(TriggerState::TrExhausted == tr3.state());
            }
        }
        
        outerTimerRdfId++;
    }

    JPH_ASSERT(victoryTriggered);
    std::cout << "Passed TestCase20: IndiWave NPC spawner\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

bool runTestCase21(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest21Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 4);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    int newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        // Handling TCP packets first, and then UDP packets, the same as C# side behavior.
        if (incomingDownsyncSnapshots21.count(outerTimerRdfId)) {
            DownsyncSnapshot* srvDownsyncSnapshot = incomingDownsyncSnapshots21[outerTimerRdfId];
            int outPostTimerRdfEvictedCnt = 0, outPostTimerRdfDelayedIfdEvictedCnt = 0;
            bool applied = reusedBattle->OnDownsyncSnapshotReceived(srvDownsyncSnapshot, &outPostTimerRdfEvictedCnt, &outPostTimerRdfDelayedIfdEvictedCnt, &newChaserRdfId, &newLcacIfdId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
        }
        if (incomingUpsyncSnapshotReqs21.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs21[outerTimerRdfId]; 
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            auto peerJoinIndex = req->join_index();
            bool applied = reusedBattle->OnUpsyncSnapshotReceived(peerJoinIndex, peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            if (120 == outerTimerRdfId) {
                JPH_ASSERT(32ul == reusedBattle->playerInputFronts[1]);
                JPH_ASSERT(54 == newChaserRdfId);
                auto lastRecvIfd = reusedBattle->ifdBuffer.GetByFrameId(25);
                JPH_ASSERT(32ul == lastRecvIfd->input_list(1));
            }
        }
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds21, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        int chaserRdfIdSt = newChaserRdfId;
        int chaserRdfIdEd = newChaserRdfId + globalPrimitiveConsts->max_chasing_render_frames_per_update();
        if (chaserRdfIdEd > outerTimerRdfId) {
            chaserRdfIdEd = outerTimerRdfId;
        }
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);
        if (120 <= outerTimerRdfId && chaserRdfIdSt < 103 && 103 <= newChaserRdfId) {
            auto targetRdf = reusedBattle->rdfBuffer.GetByFrameId(103);
            auto& targetP2 = targetRdf->players(1);
            auto& targetP2Chd = targetP2.chd();
            JPH_ASSERT(0 < targetP2Chd.btn_b_holding_rdf_cnt());
        }

        if (120 <= outerTimerRdfId && chaserRdfIdSt < 107 && 107 <= newChaserRdfId) {
            auto targetRdf = reusedBattle->rdfBuffer.GetByFrameId(107);
            auto& targetP2 = targetRdf->players(1);
            auto& targetP2Chd = targetP2.chd();
            JPH_ASSERT(0 < targetP2Chd.btn_b_holding_rdf_cnt());
        }

        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        const uint64_t ud1 = BaseBattleCollisionFilter::calcPlayerUserData(p1.join_index());
        auto& p2 = outerTimerRdf->players(1);
        auto& p2Chd = p2.chd();
        const uint64_t ud2 = BaseBattleCollisionFilter::calcPlayerUserData(p2.join_index());

        if (120 <= outerTimerRdfId && outerTimerRdfId < 240) {
            //shouldPrint = true;
        }
        
        if (shouldPrint) {
            std::cout << "TestCase21/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud1=" << ud1 << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), gud=" << p1Chd.ground_ud() << "\n\tp2Chd ud2=" << ud2 << ", cs=" << p2Chd.ch_state() << ", fc=" << p2Chd.frames_in_ch_state() << ", btn_b_holding_rdf_cnt=" << p2Chd.btn_b_holding_rdf_cnt() << ", dir=(" << p2Chd.q_x() << ", " << p2Chd.q_y() << ", " << p2Chd.q_z() << ", " << p2Chd.q_w() << "), pos=(" << p2Chd.x() << ", " << p2Chd.y() << "), vel=(" << p2Chd.vel_x() << ", " << p2Chd.vel_y() << ")" << std::endl;
        }
        
        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase21: Rollback Charge prediction\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   
    return true;
}

bool runTestCase22(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest22Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 512;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    bool victoryTriggered = false;
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds22, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase22/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);

        auto& tr1 = outerTimerRdf->triggers(0);
        auto& tr2 = outerTimerRdf->triggers(1);
        auto& tr3 = outerTimerRdf->triggers(2);

        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto p1Ud = APP_CalcPlayerUserData(p1.join_index());

        auto* stepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);

        if (180 > outerTimerRdfId) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase22/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud=" << p1Ud << ", hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ")" << std::endl;
        }

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase22: Aiming Ray\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

bool runTestCase23(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    bool doCompareWithRollback = true; 

    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest23Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    FrontendBattle* referenceBattle = static_cast<FrontendBattle*>(FRONTEND_CreateBattle(512, true));
    referenceBattle->SetFrameLogEnabled(true);
    referenceBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);
    
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0, newReferenceBattleUdpLcacIfdId = -1;
    int referenceBattleChaserRdfId = -1, referenceBattleChaserRdfIdLowerBound = -1, referenceBattleOldLcacIfdId = -1, referenceBattleNewLcacIfdId = -1, referenceBattleMaxPlayerInputFrontId = 0, referenceBattleMinPlayerInputFrontId = 0;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    jtshared::RenderFrame* referenceBattleOutRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        if (incomingUpsyncSnapshotReqs23Intime.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs23Intime[outerTimerRdfId];
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            referenceBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newReferenceBattleChaserRdfId, &newReferenceBattleUdpLcacIfdId, &referenceBattleMaxPlayerInputFrontId, &referenceBattleMinPlayerInputFrontId);
        }

        if (doCompareWithRollback) {
            if (incomingUpsyncSnapshotReqs23Rollback.count(outerTimerRdfId)) {
                auto req = incomingUpsyncSnapshotReqs23Rollback[outerTimerRdfId];
                auto peerUpsyncSnapshot = req->upsync_snapshot();
                reusedBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
                JPH_ASSERT(newUdpLcacIfdId == reusedBattle->udpLcacIfdId);
                if (240 == outerTimerRdfId) {
                    JPH_ASSERT(-1 == newUdpLcacIfdId);
                } else if (280 == outerTimerRdfId) {
                    JPH_ASSERT(5 == newUdpLcacIfdId);
                } else if (320 == outerTimerRdfId) {
                    JPH_ASSERT(16 == newUdpLcacIfdId);
                } else if (360 == outerTimerRdfId) {
                    JPH_ASSERT(16 == newUdpLcacIfdId);
                } else if (400 == outerTimerRdfId) {
                    JPH_ASSERT(32 == newUdpLcacIfdId);
                } else if (420 == outerTimerRdfId) {
                    JPH_ASSERT(32 == newUdpLcacIfdId);
                } else if (480 == outerTimerRdfId) {
                    JPH_ASSERT(127 == newUdpLcacIfdId);
                }
            }
        }

        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds23, outerTimerRdfId);
        bool referenceBattleCmdInjected = FRONTEND_UpsertSelfCmd(referenceBattle, inSingleInput, &newReferenceBattleChaserRdfId);
        if (!referenceBattleCmdInjected) {
            std::cerr << "Failed to inject cmd to referenceBattle for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        int referenceBattleChaserRdfIdEd = outerTimerRdfId;
        FRONTEND_ChaseRolledBackRdfs(referenceBattle, &newReferenceBattleChaserRdfId, true);
        FRONTEND_Step(referenceBattle);
        
        if (doCompareWithRollback) {
            bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
            if (!cmdInjected) {
                std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
                exit(1);
            }

            bool shouldPrint = false;
            int chaserRdfIdEd = outerTimerRdfId;

            FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
            FRONTEND_Step(reusedBattle);

            auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
            auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
            StepResult*  challengingStepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId); 
            JPH_ASSERT(nullptr != challengingStepResult);

            const PlayerCharacterDownsync& referencedP1 = referencedRdf->players(0);
            const CharacterDownsync& p1Chd = referencedP1.chd();
            const PlayerCharacterDownsync& referencedP2 = referencedRdf->players(1);
            const CharacterDownsync& p2Chd = referencedP2.chd();

            if (loopRdfCnt < outerTimerRdfId + 10) {
                
                //shouldPrint = true;

                BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
            } else if (109 == outerTimerRdfId) {
                auto& refBl1 = referencedRdf->bullets(0);
                auto& refBl2 = referencedRdf->bullets(1);
                JPH_ASSERT(BulletState::Vanishing == refBl1.bl_state());
                JPH_ASSERT(BulletState::Vanishing == refBl2.bl_state());
            } else if (280 == outerTimerRdfId) {
                int firstToBeConsistentRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(0);
                int lastToBeConsistentRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(4) + 1;
                for (int recRdfId = firstToBeConsistentRdfId; recRdfId <= lastToBeConsistentRdfId; recRdfId++) {
                    auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(recRdfId);
                    auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(recRdfId);
                    BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
                }
            } else if (400 == outerTimerRdfId) {
                int firstToBeConsistentRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(4);
                int lastToBeConsistentRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(32) + 1;
                for (int recRdfId = firstToBeConsistentRdfId; recRdfId <= lastToBeConsistentRdfId; recRdfId++) {
                    auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(recRdfId);
                    auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(recRdfId);
                    BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
                }
            } else if (480 == outerTimerRdfId) {
                int firstToBeConsistentRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(17);
                int lastToBeConsistentRdfId = BaseBattle::ConvertToLastUsedRenderFrameId(60) + 1;
                for (int recRdfId = firstToBeConsistentRdfId; recRdfId <= lastToBeConsistentRdfId; recRdfId++) {
                    auto referencedRdf = referenceBattle->rdfBuffer.GetByFrameId(recRdfId);
                    auto challengingRdf = reusedBattle->rdfBuffer.GetByFrameId(recRdfId);
                    BaseBattle::AssertNearlySame(referencedRdf, challengingRdf);
                }
            }

            if (shouldPrint) {
                std::cout << "TestCase23/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ")\n\tp2Chd cs=" << p2Chd.ch_state() << ", fc=" << p2Chd.frames_in_ch_state() << ", dir=(" << p2Chd.q_x() << ", " << p2Chd.q_y() << ", " << p2Chd.q_z() << ", " << p2Chd.q_w() << "), pos=(" << p2Chd.x() << ", " << p2Chd.y() << "), vel=(" << p2Chd.vel_x() << ", " << p2Chd.vel_y() << ")" << std::endl;
            }
        }
        outerTimerRdfId++;
       
    }

    std::cout << "Passed TestCase23: Pistol bullet collision\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   
    APP_DestroyBattle(referenceBattle);
    return true;
}

bool runTestCase24(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest24Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);
    
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds24, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }

        bool shouldPrint = false;
        int chaserRdfIdEd = outerTimerRdfId;

        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        StepResult*  outStepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId); 

        const PlayerCharacterDownsync& p1 = outerTimerRdf->players(0);
        const CharacterDownsync& p1Chd = p1.chd();
        const PlayerCharacterDownsync& p2 = outerTimerRdf->players(1);
        const CharacterDownsync& p2Chd = p2.chd();

        if (84 <= outerTimerRdfId && outerTimerRdfId < 124) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase24/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ")\n\tp2Chd hp=" << p2Chd.hp() << ", cs=" << p2Chd.ch_state() << ", fc=" << p2Chd.frames_in_ch_state() << ", dir=(" << p2Chd.q_x() << ", " << p2Chd.q_y() << ", " << p2Chd.q_z() << ", " << p2Chd.q_w() << "), pos=(" << p2Chd.x() << ", " << p2Chd.y() << "), vel=(" << p2Chd.vel_x() << ", " << p2Chd.vel_y() << ")" << std::endl;
        }

        if (420 == outerTimerRdfId) {
            JPH_ASSERT(0 >= p1Chd.atk1_magazine().quota());
        } else if (450 == outerTimerRdfId) {
            JPH_ASSERT(0 < p1Chd.atk1_magazine().quota());
        }
        outerTimerRdfId++;
       
    }

    std::cout << "Passed TestCase24: Pistol magazine reload\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   
    return true;
}

bool runTestCase25(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest25Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds25, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }

        bool shouldPrint = false;
        int chaserRdfIdEd = outerTimerRdfId;

        FRONTEND_Step(reusedBattle);

        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        StepResult* outStepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);

        const PlayerCharacterDownsync& p1 = outerTimerRdf->players(0);
        const CharacterDownsync& p1Chd = p1.chd();

        const Trap& trap1 = outerTimerRdf->dynamic_traps(0);
        const uint64_t trap1Ud = APP_CalcTrapUserData(trap1.id());

        const Trap& trap2 = outerTimerRdf->dynamic_traps(1);
        const uint64_t trap2Ud = APP_CalcTrapUserData(trap2.id());

        if (446 <= outerTimerRdfId && outerTimerRdfId < 550) {
            //shouldPrint = true;
        }

        if (trap1Ud == p1Chd.ground_ud()) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase25/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", gud=" << p1Chd.ground_ud() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), ground_vel=(" << p1Chd.ground_vel_x() << ", " << p1Chd.ground_vel_y() << ")\n\ttrap1 ud=" << trap1Ud << ", pos=(" << trap1.x() << ", " << trap1.y() << "), vel=(" << trap1.vel_x() << ", " << trap1.vel_y() << "), dir=(" << trap1.q_x() << ", " << trap1.q_y() << ", " << trap1.q_z() << ", " << trap1.q_w() << "), ang_vel=(" << trap1.ang_vel_x() << ", " << trap1.ang_vel_y() << ", " << trap1.ang_vel_z() << ")\n\ttrap2 ud=" << trap2Ud << ", pos=(" << trap2.x() << ", " << trap2.y() << "), vel=(" << trap2.vel_x() << ", " << trap2.vel_y() << "), dir=(" << trap2.q_x() << ", " << trap2.q_y() << ", " << trap2.q_z() << ", " << trap2.q_w() << "), ang_vel=(" << trap2.ang_vel_x() << ", " << trap2.ang_vel_y() << ", " << trap2.ang_vel_z() << ")" << std::endl;
        }

        if (280 == outerTimerRdfId) {
            JPH_ASSERT(trap1Ud == p1Chd.ground_ud());
            JPH_ASSERT(0 < p1Chd.vel_x());
            JPH_ASSERT(Idle1 == p1Chd.ch_state());
        } else if (490 <= outerTimerRdfId && outerTimerRdfId < 500) {
            JPH_ASSERT(CrouchIdle1 == p1Chd.ch_state());
        } else if (510 == outerTimerRdfId) {
            JPH_ASSERT(Sliding == p1Chd.ch_state());
            JPH_ASSERT(0 < p1Chd.vel_x());
        } else if (600 == outerTimerRdfId) {
            JPH_ASSERT(CrouchIdle1 == p1Chd.ch_state());
        }

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase25: Conveyor belt and basic rotating platform\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

bool runTestCase26(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest26Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds26, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }

        bool shouldPrint = false;
        int chaserRdfIdEd = outerTimerRdfId;

        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        StepResult* outStepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);

        const PlayerCharacterDownsync& p1 = outerTimerRdf->players(0);
        const CharacterDownsync& p1Chd = p1.chd();

        const NpcCharacterDownsync& npc1 = outerTimerRdf->npcs(0);
        const CharacterDownsync& npc1Chd = npc1.chd();

        const Trap& tp1 = outerTimerRdf->dynamic_traps(0);
        const uint64_t tp1Ud = APP_CalcTrapUserData(tp1.id());

        if (0 <= outerTimerRdfId && outerTimerRdfId < 300) {
            //shouldPrint=true;
        }

        if (shouldPrint) {
            std::cout << "TestCase26/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", gud=" << p1Chd.ground_ud() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), ground_vel=(" << p1Chd.ground_vel_x() << ", " << p1Chd.ground_vel_y() << "), ground_ud=" << p1Chd.ground_ud() << "\n\tnpc1Chd hp=" << npc1Chd.hp() << ", cs=" << npc1Chd.ch_state() << ", fc=" << npc1Chd.frames_in_ch_state() << ", dir=(" << npc1Chd.q_x() << ", " << npc1Chd.q_y() << ", " << npc1Chd.q_z() << ", " << npc1Chd.q_w() << "), pos=(" << npc1Chd.x() << ", " << npc1Chd.y() << "), vel=(" << npc1Chd.vel_x() << ", " << npc1Chd.vel_y() << "), ground_vel=(" << npc1Chd.ground_vel_x() << ", " << npc1Chd.ground_vel_y() << "), ground_ud=" << npc1Chd.ground_ud() << "\n\ttrap1, pos=(" << tp1.x() << ", " << tp1.y() << "), q=(" << tp1.q_x() << ", " << tp1.q_y() << ", " << tp1.q_z() << ", " << tp1.q_w() << "), vel=(" << tp1.vel_x() << ", " << tp1.vel_y() << "), trapState=" << (int)tp1.trap_state() << ", framesInTrapState=" << tp1.frames_in_trap_state() << ", ud=" << APP_CalcTrapUserData(tp1.id()) << std::endl;
        }

         if (105 == outerTimerRdfId) {
            JPH_ASSERT(0 == npc1Chd.ground_ud());
            JPH_ASSERT(0 < npc1Chd.vel_y());
            JPH_ASSERT(0 > npc1Chd.vel_x());
            JPH_ASSERT(CharacterState::InAirIdle1ByJump == npc1Chd.ch_state()); // Jumping onto sliding platform
        } else if (250 == outerTimerRdfId) {
            JPH_ASSERT(Sliding == p1Chd.ch_state());
            JPH_ASSERT(tp1Ud == npc1Chd.ground_ud()); 
            JPH_ASSERT(BaseBattleCollisionFilter::IsLengthNearZero(tp1.vel_x() - npc1Chd.ground_vel_x())); 
        } else if (280 == outerTimerRdfId) {
            JPH_ASSERT(tp1Ud == npc1Chd.ground_ud()); // Jumped onto sliding platform
        } else if (300 == outerTimerRdfId) {
            JPH_ASSERT(CrouchIdle1 == p1Chd.ch_state());
        }

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase26: Force crouching\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

bool runTestCase27(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest27Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    
    int landingRdfId = 0;
    int transitToSlidingRdfId = 0;
    int transitOutsideSlidingRdfId = 0;
    int transitToAtkRdfId = 0;

    uint64_t oldGroundUd = 0;
    CharacterState oldChState = CharacterState::InAirIdle1NoJump;

    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds27, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }

        bool shouldPrint = false;
        int chaserRdfIdEd = outerTimerRdfId;

        FRONTEND_Step(reusedBattle);

        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        StepResult* outStepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);

        const PlayerCharacterDownsync& p1 = outerTimerRdf->players(0);
        const CharacterDownsync& p1Chd = p1.chd();

        const NpcCharacterDownsync& npc1 = outerTimerRdf->npcs(0);
        const CharacterDownsync& npc1Chd = npc1.chd();

        if (0 == transitToSlidingRdfId) {
            if ((Idle1 == oldChState || Walking == oldChState) && Sliding == p1Chd.ch_state()) {
                transitToSlidingRdfId = outerTimerRdfId;
            }
        } else {
            if (0 == transitOutsideSlidingRdfId) {
                if (Sliding == oldChState && (Idle1 == p1Chd.ch_state() || Walking == p1Chd.ch_state())) {
                    transitOutsideSlidingRdfId = outerTimerRdfId;
                }
            }
        }

        if (0 == transitToAtkRdfId) {
            if ((Idle1 == oldChState || Walking == oldChState) && Atk1 == p1Chd.ch_state()) {
                transitToAtkRdfId = outerTimerRdfId;
            }
        }

        if (272 <= outerTimerRdfId && outerTimerRdfId < 380) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase27/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", gud=" << p1Chd.ground_ud() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), ground_vel=(" << p1Chd.ground_vel_x() << ", " << p1Chd.ground_vel_y() << ")\n\tnpc1Chd hp=" << npc1Chd.hp() << ", cs=" << npc1Chd.ch_state() << ", fc=" << npc1Chd.frames_in_ch_state() << ", dir=(" << npc1Chd.q_x() << ", " << npc1Chd.q_y() << ", " << npc1Chd.q_z() << ", " << npc1Chd.q_w() << "), pos=(" << npc1Chd.x() << ", " << npc1Chd.y() << "), vel=(" << npc1Chd.vel_x() << ", " << npc1Chd.vel_y() << ")" << std::endl;
        }

        if (0 != transitToSlidingRdfId && transitToSlidingRdfId <= outerTimerRdfId && (0 == transitOutsideSlidingRdfId || outerTimerRdfId < transitOutsideSlidingRdfId)) {
            JPH_ASSERT(CharacterState::Sliding == p1Chd.ch_state());
            JPH_ASSERT((outerTimerRdfId - transitToSlidingRdfId)  == p1Chd.frames_in_ch_state());
            JPH_ASSERT(0 < p1Chd.btn_b_holding_rdf_cnt());
        }

        if (0 == transitToAtkRdfId || outerTimerRdfId < transitToAtkRdfId) {
            JPH_ASSERT(0 < p1Chd.btn_b_holding_rdf_cnt());
        }

        if (360 == outerTimerRdfId) {
            JPH_ASSERT(72 == npc1Chd.hp());
            JPH_ASSERT(0 > npc1Chd.vel_x());
            JPH_ASSERT(NpcGoal::NHuntThenPatrol == npc1.goal_as_npc());
            JPH_ASSERT(0 != npc1Chd.locking_on_ud());
        }

        oldGroundUd = p1Chd.ground_ud();
        oldChState = p1Chd.ch_state();
        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase27: NPC bullet hit reaction from far away offender\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

bool runTestCase28(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest28Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 800;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds28, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }

        bool shouldPrint = false;
        int chaserRdfIdEd = outerTimerRdfId;

        FRONTEND_Step(reusedBattle);

        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        StepResult* outStepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);

        const PlayerCharacterDownsync& p1 = outerTimerRdf->players(0);
        const CharacterDownsync& p1Chd = p1.chd();

        const NpcCharacterDownsync& npc1 = outerTimerRdf->npcs(0);
        const CharacterDownsync& npc1Chd = npc1.chd();

        if (66 <= outerTimerRdfId && outerTimerRdfId < 72) {
            //shouldPrint = true;
        }

        if (200 <= outerTimerRdfId && outerTimerRdfId < 320) {
            //shouldPrint = true;
        }

        if (367 <= outerTimerRdfId && outerTimerRdfId < 480) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase28/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", gud=" << p1Chd.ground_ud() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), ground_vel=(" << p1Chd.ground_vel_x() << ", " << p1Chd.ground_vel_y() << ")\n\tnpc1Chd hp=" << npc1Chd.hp() << ", mp=" << npc1Chd.mp() << ", cs=" << npc1Chd.ch_state() << ", fc=" << npc1Chd.frames_in_ch_state() << ", dir=(" << npc1Chd.q_x() << ", " << npc1Chd.q_y() << ", " << npc1Chd.q_z() << ", " << npc1Chd.q_w() << "), pos=(" << npc1Chd.x() << ", " << npc1Chd.y() << "), vel=(" << npc1Chd.vel_x() << ", " << npc1Chd.vel_y() << "), cuedCmd=" << npc1.cached_cue_cmd() << std::endl;
        }

        if (67 == outerTimerRdfId) {
            JPH_ASSERT(0 == npc1Chd.vel_x());
            JPH_ASSERT(globalPrimitiveConsts->no_skill() != npc1Chd.active_skill_id());
            JPH_ASSERT(globalPrimitiveConsts->no_skill_hit() != npc1Chd.active_skill_hit());
        } else if (68 == outerTimerRdfId) {
            const Bullet& bl1 = outerTimerRdf->bullets(0);
            JPH_ASSERT(1 == bl1.id());
            JPH_ASSERT(0 > bl1.vel_x());
            JPH_ASSERT(4 == outerTimerRdf->bullet_count());
        } else if (201 == outerTimerRdfId) {
            // Fled due to not enough MP.
            JPH_ASSERT(3 == npc1.cached_cue_cmd());
            JPH_ASSERT(0 < npc1Chd.vel_x());
            JPH_ASSERT(0 == npc1Chd.locking_on_ud());
            JPH_ASSERT(NpcGoal::NPatrol == npc1.goal_as_npc());
        } else if (260 == outerTimerRdfId) {
            // Stopped by MvBlocker due to fleeing grace period.
            JPH_ASSERT(0 == npc1.cached_cue_cmd());
            JPH_ASSERT(0 < npc1.last_fled_rdf_id());
            JPH_ASSERT(300 > npc1Chd.mp());
            JPH_ASSERT(BaseBattle::IsLengthNearZero(npc1Chd.vel_x()*globalPrimitiveConsts->estimated_seconds_per_rdf()));
            JPH_ASSERT(0 == npc1Chd.locking_on_ud());
            JPH_ASSERT(NpcGoal::NPatrol == npc1.goal_as_npc());
        } else if (400 == outerTimerRdfId) {
            JPH::Quat npc1ChdQ(npc1Chd.q_x(), npc1Chd.q_y(), npc1Chd.q_z(), npc1Chd.q_w());
            JPH_ASSERT(cTurnbackAroundYAxis.IsClose(npc1ChdQ)); // Got enough MP and thus turnaround to attack again
            JPH_ASSERT(globalPrimitiveConsts->no_skill() != npc1Chd.active_skill_id());
            JPH_ASSERT(globalPrimitiveConsts->no_skill_hit() != npc1Chd.active_skill_hit());

            int p1Hp = p1Chd.hp();
            JPH_ASSERT(142 == p1Hp);
        } else if (480 == outerTimerRdfId) {
            int p1Hp = p1Chd.hp();
            JPH_ASSERT(134 == p1Hp);
        }
        
        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase28: BlackShooter1 attack\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

bool runTestCase29(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest29Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 900;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;

    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    float npc1NotEnoughMpX = 0;
    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds29, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }

        bool shouldPrint = false;
        int chaserRdfIdEd = outerTimerRdfId;

        FRONTEND_Step(reusedBattle);

        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        StepResult* outStepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);

        const PlayerCharacterDownsync& p1 = outerTimerRdf->players(0);
        const CharacterDownsync& p1Chd = p1.chd();

        const NpcCharacterDownsync& npc1 = outerTimerRdf->npcs(0);
        const CharacterDownsync& npc1Chd = npc1.chd();

        if (240 <= outerTimerRdfId && outerTimerRdfId < 300) {
            //shouldPrint = true;
        }

        if (666 <= outerTimerRdfId && outerTimerRdfId < loopRdfCnt) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase29/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fr=" << p1Chd.frames_to_recover() << ", fc=" << p1Chd.frames_in_ch_state() << ", gud=" << p1Chd.ground_ud() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), gv=(" << p1Chd.ground_vel_x() << ", " << p1Chd.ground_vel_y() << ")\n\tnpc1Chd hp=" << npc1Chd.hp() << ", mp=" << npc1Chd.mp() << ", cs=" << npc1Chd.ch_state() << ", fr=" << npc1Chd.frames_to_recover() << ", fc=" << npc1Chd.frames_in_ch_state() << ", dir=(" << npc1Chd.q_x() << ", " << npc1Chd.q_y() << ", " << npc1Chd.q_z() << ", " << npc1Chd.q_w() << "), pos=(" << npc1Chd.x() << ", " << npc1Chd.y() << "), vel=(" << npc1Chd.vel_x() << ", " << npc1Chd.vel_y() << "), cuedCmd=" << npc1.cached_cue_cmd() << ", toRevengeUd=" << npc1.to_revenge_ud() << ", lockingOnUd=" << npc1Chd.locking_on_ud() << std::endl;
        }


        if (325 == outerTimerRdfId) {
            JPH_ASSERT(1 == outerTimerRdf->bullet_count());
            const Bullet& bl1 = outerTimerRdf->bullets(0);
            JPH_ASSERT(1 == bl1.id());
            JPH_ASSERT(Active == bl1.bl_state());
            JPH_ASSERT(1 == bl1.team_id());
            JPH_ASSERT(1 == bl1.active_skill_hit());
            JPH_ASSERT(0 < bl1.vel_y());
        } else if (350 == outerTimerRdfId) {
            JPH_ASSERT(1 == outerTimerRdf->bullet_count());
            const Bullet& bl1 = outerTimerRdf->bullets(0);
            JPH_ASSERT(1 == bl1.id());
            JPH_ASSERT(Active == bl1.bl_state());
            JPH_ASSERT(1 == bl1.team_id());
            JPH_ASSERT(1 == bl1.active_skill_hit());
            JPH_ASSERT(0 > bl1.vel_y()); // Gravity flipped "vel_y"
        } else if (361 == outerTimerRdfId) {
            JPH_ASSERT(1 == outerTimerRdf->bullet_count());
            const Bullet& bl1 = outerTimerRdf->bullets(0);
            JPH_ASSERT(1 == bl1.id());
            JPH_ASSERT(Active == bl1.bl_state());
            JPH_ASSERT(1 == bl1.team_id());
            JPH_ASSERT(1 == bl1.active_skill_hit());
            JPH_ASSERT(0 < bl1.vel_y()); // Bounced up
        } else if (402 == outerTimerRdfId) {
            JPH_ASSERT(1 == outerTimerRdf->bullet_count());
            const Bullet& bl1 = outerTimerRdf->bullets(0);
            JPH_ASSERT(1 == bl1.id());
            JPH_ASSERT(Active == bl1.bl_state());
            JPH_ASSERT(1 == bl1.team_id());
            JPH_ASSERT(1 == bl1.active_skill_hit());
        } else if (666 == outerTimerRdfId) {
            // Check NPC1 revenge attacking states
            npc1NotEnoughMpX = npc1Chd.x();
            JPH_ASSERT(Atk1 == npc1Chd.ch_state());
            JPH_ASSERT(0 == npc1.cached_cue_cmd());
            JPH_ASSERT(NpcGoal::NIdleIfGoHuntingThenPatrol == npc1.goal_as_npc());
            JPH_ASSERT(0 == npc1Chd.vel_x());
        } else if (715 == outerTimerRdfId) {
            // Check NPC1 emitted TimedBomb states
            const Bullet& bl1 = outerTimerRdf->bullets(0);
            JPH_ASSERT(4 == bl1.id());
            JPH_ASSERT(Active == bl1.bl_state());
            JPH_ASSERT(2 == bl1.team_id());
            JPH_ASSERT(1 == bl1.active_skill_hit());
            JPH_ASSERT(0 < bl1.vel_y());
        } else if (760 == outerTimerRdfId) {
            JPH_ASSERT(npc1NotEnoughMpX == npc1Chd.x());
            JPH_ASSERT(0 == npc1.cached_cue_cmd());
            JPH_ASSERT(NpcGoal::NIdleIfGoHuntingThenPatrol == npc1.goal_as_npc());
            JPH_ASSERT(0 == npc1Chd.vel_x());
        } else if (820 == outerTimerRdfId) {
            JPH_ASSERT(4 == npc1.cached_cue_cmd());
            JPH_ASSERT(NpcGoal::NHuntThenPatrol == npc1.goal_as_npc());
            JPH_ASSERT(0 > npc1Chd.vel_x());
        } else if (865 == outerTimerRdfId) {
            JPH_ASSERT(CharacterState::Atk1 == npc1Chd.ch_state());
            JPH_ASSERT(40 == npc1Chd.mp());
        }

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase29: BlackThrower1 attack\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

bool runTestCase30(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest30Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = 754;
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;

    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds30, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }

        bool shouldPrint = false;
        int chaserRdfIdEd = outerTimerRdfId;

        FRONTEND_Step(reusedBattle);

        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        StepResult* outStepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);

        const PlayerCharacterDownsync& p1 = outerTimerRdf->players(0);
        const CharacterDownsync& p1Chd = p1.chd();

        const NpcCharacterDownsync& npc1 = outerTimerRdf->npcs(0);
        const CharacterDownsync& npc1Chd = npc1.chd();

        if (240 <= outerTimerRdfId && outerTimerRdfId < 300) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase30/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", gud=" << p1Chd.ground_ud() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), ground_vel=(" << p1Chd.ground_vel_x() << ", " << p1Chd.ground_vel_y() << ")\n\tnpc1Chd hp=" << npc1Chd.hp() << ", mp=" << npc1Chd.mp() << ", cs=" << npc1Chd.ch_state() << ", fc=" << npc1Chd.frames_in_ch_state() << ", dir=(" << npc1Chd.q_x() << ", " << npc1Chd.q_y() << ", " << npc1Chd.q_z() << ", " << npc1Chd.q_w() << "), pos=(" << npc1Chd.x() << ", " << npc1Chd.y() << "), vel=(" << npc1Chd.vel_x() << ", " << npc1Chd.vel_y() << "), cuedCmd=" << npc1.cached_cue_cmd() << std::endl;
        }

        if (755 == outerTimerRdfId) {
            JPH_ASSERT(1 == outerTimerRdf->bullet_count());
            const Bullet& bl1 = outerTimerRdf->bullets(0);
            JPH_ASSERT(BulletState::StartUp == bl1.bl_state());
        }

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase30: Left shifting dead bullets\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

bool runTestCase31(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest31Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    bool victoryTriggered = false;
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds31, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase31/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);

        auto& tr1 = outerTimerRdf->triggers(0);
        auto& tr2 = outerTimerRdf->triggers(1);
        auto& tr3 = outerTimerRdf->triggers(2);

        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto p1Ud = APP_CalcPlayerUserData(p1.join_index());

        auto* stepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);
        int fulfilledTriggersSize = stepResult->fulfilled_triggers_cnt();
        int npcCount = outerTimerRdf->npc_count();

        if (180 > outerTimerRdfId) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase31/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud=" << p1Ud << ", hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ")" << ", stepResult fulfilledTriggersSize=" << fulfilledTriggersSize << ", npcCount=" << npcCount << std::endl;
        }

        if (1 == outerTimerRdfId) {
            JPH_ASSERT(2 == tr1.topo_lv());
            JPH_ASSERT(3 == tr1.quota());

            JPH_ASSERT(3 == tr2.topo_lv());
            JPH_ASSERT(1 == tr3.topo_lv());
        } else if (18 == outerTimerRdfId) {
            JPH_ASSERT(1 == fulfilledTriggersSize);
            JPH_ASSERT(42 == stepResult->fulfilled_triggers(0).id());
        } else if (19 == outerTimerRdfId) {
            JPH_ASSERT(1 == fulfilledTriggersSize);
            JPH_ASSERT(43 == stepResult->fulfilled_triggers(0).id());
        } else if (50 == outerTimerRdfId) {
            JPH_ASSERT(1 == npcCount);
        } else if (108 == outerTimerRdfId) {
            JPH_ASSERT(2 == npcCount);
        } else if (249 == outerTimerRdfId) {
            JPH_ASSERT(0 == npcCount);
            if (TriggerState::TrReady == tr2.state() || TriggerState::TrExhaustedYetListening == tr2.state()) {
                JPH_ASSERT(1 == tr2.main_cycle_mask_to_fulfill());
            } else {
                JPH_ASSERT(0 == tr2.main_cycle_mask_to_fulfill());
            }
        } else if (253 == outerTimerRdfId) {
            JPH_ASSERT(1 == fulfilledTriggersSize);
            JPH_ASSERT(42 == stepResult->fulfilled_triggers(0).id());
            JPH_ASSERT(1 == tr1.quota());
        } else if (331 == outerTimerRdfId) {
            JPH_ASSERT(3 == npcCount);
        } else if (353 == outerTimerRdfId) {
            JPH_ASSERT(4 == npcCount);
            auto& npc1 = outerTimerRdf->npcs(0);
            auto& npc1Chd = npc1.chd();
            JPH_ASSERT(0 >= npc1Chd.hp());

            auto& npc2 = outerTimerRdf->npcs(1);
            auto& npc2Chd = npc2.chd();
            JPH_ASSERT(0 < npc2Chd.hp());

            auto& npc3 = outerTimerRdf->npcs(2);
            auto& npc3Chd = npc3.chd();
            JPH_ASSERT(0 < npc3Chd.hp());
            
            auto& npc4 = outerTimerRdf->npcs(3);
            auto& npc4Chd = npc4.chd();
            JPH_ASSERT(0 < npc4Chd.hp());
            
            JPH_ASSERT(1 == tr2.quota());
        } else if (750 == outerTimerRdfId) {
            JPH_ASSERT(0 >= tr2.quota());
        }
        
        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase31: IndiWave NPC spawner multiple waves\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

bool runTestCase32(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest32Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    bool victoryTriggered = false;
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds32, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase32/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);

        auto& tp1 = outerTimerRdf->dynamic_traps(0);

        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto p1Ud = APP_CalcPlayerUserData(p1.join_index());

        auto* stepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);

        if (8 < outerTimerRdfId && 240 > outerTimerRdfId) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            JPH::Quat tp1Q(tp1.q_x(), tp1.q_y(), tp1.q_z(), tp1.q_w());
            Vec3 tp1QAxis;
            float tp1QAngle;
            tp1Q.GetAxisAngle(tp1QAxis, tp1QAngle);
            float tp1QAngleDegrees = tp1QAngle * 180.0f / JPH_PI;
            std::cout << "TestCase32/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud=" << p1Ud << ", hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ")" << ", tpQ1Axis=(" << tp1QAxis.GetX() << "," << tp1QAxis.GetY() << "," << tp1QAxis.GetZ() << "), tp1QAngleDegrees=" << tp1QAngleDegrees << std::endl;
        }

        if (10 <= outerTimerRdfId && outerTimerRdfId <= 60) {
            JPH_ASSERT(CharacterState::CrouchIdle1 == p1Chd.ch_state());
        } else if (70 <= outerTimerRdfId) {
            JPH_ASSERT(CharacterState::CrouchIdle1 != p1Chd.ch_state());
        }
        
        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase32: Rotating platform force crouching negative z-ang-vel\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

bool runTestCase33(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest33Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    bool victoryTriggered = false;
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds33, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase33/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);

        auto& tp1 = outerTimerRdf->dynamic_traps(0);

        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto p1Ud = APP_CalcPlayerUserData(p1.join_index());

        auto* stepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);

        if (400 < outerTimerRdfId && 800 >= outerTimerRdfId) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            JPH::Quat tp1Q(tp1.q_x(), tp1.q_y(), tp1.q_z(), tp1.q_w());
            Vec3 tp1QAxis;
            float tp1QAngle;
            tp1Q.GetAxisAngle(tp1QAxis, tp1QAngle);
            float tp1QAngleDegrees = tp1QAngle * 180.0f / JPH_PI;
            std::cout << "TestCase33/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud=" << p1Ud << ", hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ")" << ", tpQ1Axis=(" << tp1QAxis.GetX() << "," << tp1QAxis.GetY() << "," << tp1QAxis.GetZ() << "), tp1QAngleDegrees=" << tp1QAngleDegrees << std::endl;
        }

        JPH_ASSERT(CharacterState::CrouchIdle1 != p1Chd.ch_state());
        if (800 <= outerTimerRdfId) {
            JPH_ASSERT(92.f <= p1Chd.x());
        }

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase33: Rotating platform force crouching positive z-ang-vel\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

bool runTestCase34(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest34Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    bool victoryTriggered = false;
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds34, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase34/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);

        auto& tr1 = outerTimerRdf->triggers(0);
        auto tr1Ud = APP_CalcTriggerUserData(tr1.id());

        auto& tr2 = outerTimerRdf->triggers(1);
        auto tr2Ud = APP_CalcTriggerUserData(tr2.id());

        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto p1Ud = APP_CalcPlayerUserData(p1.join_index());

        auto* stepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);

        int pickableCnt = outerTimerRdf->pickable_count();

        if (130 < outerTimerRdfId && 222 >= outerTimerRdfId) {
            //shouldPrint = true;
        }

        if (420 < outerTimerRdfId && 600 >= outerTimerRdfId) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase34/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud=" << p1Ud << ", hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), pickableCnt=" << pickableCnt << std::endl;
        }

        if (50 == outerTimerRdfId) {
            JPH_ASSERT(1 == stepResult->prepared_trigger_uds_cnt());
            JPH_ASSERT(1 == tr1.main_cycle_mask_to_fulfill());
            JPH_ASSERT(2 == tr1.quota());
        } else if (132 == outerTimerRdfId) {
            JPH_ASSERT(TriggerState::TrCoolingDown == tr1.state());
            JPH_ASSERT(0 == stepResult->prepared_trigger_uds_cnt());
            JPH_ASSERT(1 == stepResult->fulfilled_triggers_cnt());
            JPH_ASSERT(0 == tr1.main_cycle_mask_to_fulfill());
            JPH_ASSERT(1 == tr1.quota());
        } else if (190 == outerTimerRdfId) {
            JPH_ASSERT(2 == pickableCnt);
            JPH_ASSERT(0 == tr1.main_cycle_mask_to_fulfill());
            JPH_ASSERT(1 == tr1.quota());
            JPH_ASSERT(TriggerState::TrCoolingDown == tr1.state());
        } else if (313 == outerTimerRdfId) {
            JPH_ASSERT(0 == tr1.main_cycle_mask_to_fulfill());
            JPH_ASSERT(1 == tr1.quota());
            JPH_ASSERT(TriggerState::TrCooledDown == tr1.state());
            JPH_ASSERT(1 == pickableCnt); // the first one picked up, the second one remains
        } else if (320 == outerTimerRdfId) {
            JPH_ASSERT(1 == tr1.main_cycle_mask_to_fulfill());
            JPH_ASSERT(1 == tr1.quota());
            JPH_ASSERT(TriggerState::TrReady == tr1.state());
            JPH_ASSERT(1 == stepResult->prepared_trigger_uds_cnt());
        } else if (360 == outerTimerRdfId) {
            JPH_ASSERT(0 == stepResult->prepared_trigger_uds_cnt());
            JPH_ASSERT(0 == tr1.main_cycle_mask_to_fulfill());
            JPH_ASSERT(0 == tr1.quota());
            JPH_ASSERT(TriggerState::TrExhausted == tr1.state());
            JPH_ASSERT(1 == pickableCnt); // the second one remains
            auto& pk1 = outerTimerRdf->pickables(0);
            JPH_ASSERT(PickableState::PIdle == pk1.pk_state());
        } else if (390 == outerTimerRdfId) {
            JPH_ASSERT(TriggerState::TrExhausted == tr1.state());
            JPH_ASSERT(3 == pickableCnt);
            auto& pk1 = outerTimerRdf->pickables(0);
            JPH_ASSERT(PickableState::PIdle == pk1.pk_state());
            auto& pk2 = outerTimerRdf->pickables(1);
            JPH_ASSERT(PickableState::PIdle == pk2.pk_state());
        } else if (420 == outerTimerRdfId) {
            JPH_ASSERT(TriggerState::TrExhausted == tr1.state());
            JPH_ASSERT(3 == pickableCnt); // All spawned by "triggerId=43" picked up by far
        } else if (421 == outerTimerRdfId) {
            JPH_ASSERT(TriggerState::TrExhausted == tr1.state());
            JPH_ASSERT(2 == pickableCnt); // 1 left shifted
        } else if (437 == outerTimerRdfId) {
            JPH_ASSERT(TriggerState::TrExhausted == tr1.state());
            JPH_ASSERT(3 == pickableCnt); // 1 dropped from exhausted NPC
        } else if (443 == outerTimerRdfId) {
            JPH_ASSERT(TriggerState::TrExhausted == tr1.state());
            JPH_ASSERT(TriggerState::TrExhaustedYetListening == tr2.state());
            JPH_ASSERT(2 == pickableCnt); // 1 left shifted
            auto& pk1 = outerTimerRdf->pickables(0);
            JPH_ASSERT(PickableState::PIdle == pk1.pk_state());
            auto& pk2 = outerTimerRdf->pickables(1);
            JPH_ASSERT(PickableState::PIdle == pk2.pk_state());
        }

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase34: Pattern-f trigger\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

bool runTestCase35(std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    FrontendBattle* offlineBattle = static_cast<FrontendBattle*>(FRONTEND_CreateBattle(512, false));
    std::cout << "TestCase35/Created Offline battle = " << offlineBattle << std::endl;

    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest35Data(initializerMapData, hulls, theAllocator);
    offlineBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int jumpedTimerRdfId = INT_MAX - 16;

    {
        offlineBattle->timerRdfId = jumpedTimerRdfId; 
        int toUseNewIfdId = BaseBattle::ConvertToDelayedInputFrameId(jumpedTimerRdfId);
        offlineBattle->ifdBuffer.StFrameId = toUseNewIfdId;
        offlineBattle->ifdBuffer.EdFrameId = toUseNewIfdId;
        offlineBattle->ifdBuffer.Cnt = 0;
        offlineBattle->ifdBuffer.St = 0;
        offlineBattle->ifdBuffer.Ed = 0;

        RenderFrame* toReuseRdf = offlineBattle->rdfBuffer.GetFirst();
        toReuseRdf->set_id(jumpedTimerRdfId);
        offlineBattle->rdfBuffer.StFrameId = jumpedTimerRdfId;
        offlineBattle->rdfBuffer.EdFrameId = jumpedTimerRdfId+1;
        offlineBattle->rdfBuffer.Cnt = 1;
        offlineBattle->rdfBuffer.St = 0;
        offlineBattle->rdfBuffer.Ed = 1;
    }

    int outerTimerRdfId = jumpedTimerRdfId;
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    bool victoryTriggered = false;
    while (jumpedTimerRdfId <= outerTimerRdfId || loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds35, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(offlineBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase35/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(offlineBattle);

        RenderFrame* outerTimerRdf = offlineBattle->rdfBuffer.GetLast();

        auto& tr1 = outerTimerRdf->triggers(0);
        auto tr1Ud = APP_CalcTriggerUserData(tr1.id());

        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto p1Ud = APP_CalcPlayerUserData(p1.join_index());

        auto* stepResult = offlineBattle->stepResultBuffer.GetLast();

        int pickableCnt = outerTimerRdf->pickable_count();

        if (shouldPrint) {
            std::cout << "TestCase35/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud=" << p1Ud << ", hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), pickableCnt=" << pickableCnt << std::endl;
        }

        outerTimerRdfId = offlineBattle->timerRdfId;
    }

    JPH_ASSERT(outerTimerRdfId == loopRdfCnt);

    theAllocator->Reset();
    APP_DestroyBattle(offlineBattle);
    std::cout << "Passed TestCase35: TimerRdfId recycling\n" << std::endl;

    return true;
}

bool runTestCase36(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest36Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;
    
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds36, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }

        bool shouldPrint = false;
        int chaserRdfIdEd = outerTimerRdfId;

        FRONTEND_Step(reusedBattle);

        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        StepResult* outStepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);

        const PlayerCharacterDownsync& p1 = outerTimerRdf->players(0);
        const CharacterDownsync& p1Chd = p1.chd();

        const Trap& trap1 = outerTimerRdf->dynamic_traps(0);
        const uint64_t trap1Ud = APP_CalcTrapUserData(trap1.id());

        const Trigger& trigger1 = outerTimerRdf->triggers(0);
        const uint64_t trigger1Ud = APP_CalcTrapUserData(trigger1.id());

        if (446 <= outerTimerRdfId && outerTimerRdfId < 550) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase36/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", gud=" << p1Chd.ground_ud() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), ground_vel=(" << p1Chd.ground_vel_x() << ", " << p1Chd.ground_vel_y() << ")\n\ttrap1 ud=" << trap1Ud << ", pos=(" << trap1.x() << ", " << trap1.y() << "), vel=(" << trap1.vel_x() << ", " << trap1.vel_y() << "), dir=(" << trap1.q_x() << ", " << trap1.q_y() << ", " << trap1.q_z() << ", " << trap1.q_w() << "), ang_vel=(" << trap1.ang_vel_x() << ", " << trap1.ang_vel_y() << ", " << trap1.ang_vel_z() << ")" << std::endl;
        }

        if (62 == outerTimerRdfId) {
            JPH_ASSERT(TrapState::TpIdle == trap1.trap_state());
            JPH_ASSERT(12 == trigger1.quota());
        } else if (150 == outerTimerRdfId) {
            JPH_ASSERT(TrapState::TpIdle == trap1.trap_state());
            JPH_ASSERT(12 == trigger1.quota());
        } else if (181 == outerTimerRdfId) {
            JPH_ASSERT(TrapState::TpWalking == trap1.trap_state());
            JPH_ASSERT(11 == trigger1.quota());
        } else if (220 == outerTimerRdfId) {
            JPH_ASSERT(TrapState::TpWalking == trap1.trap_state());
            JPH_ASSERT(11 == trigger1.quota());
        } else if (320 == outerTimerRdfId) {
            JPH_ASSERT(TrapState::TpIdle == trap1.trap_state());
            JPH_ASSERT(11 == trigger1.quota());
        } else if (1023 == outerTimerRdfId) {
            JPH_ASSERT(TrapState::TpIdle == trap1.trap_state());
            JPH_ASSERT(10 == trigger1.quota());
        }
        
        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase36: Atk trigger and rotating platform interaction\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

bool runTestCase37(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest37Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;

    int firstDef1StartedRdfId = 0;
    int firstDef1AtkedStartedRdfId = 0;
    int firstDef1BrokenRdfId = 0;
    int firstDef1BrokenExtendedRdfId = 0;
    int firstDef1BrokenRecoveredRdfId = 0;

    int secondDef1StartedRdfId = 0;
    int backAtked1StartedRdfId = 0;

    int thirdDef1StartedRdfId = 0;
    int thirdDef1EndedRdfId = 0;

    CharacterState oldP1ChdState = Idle1;
    int oldP1Def1BrokenRdfCountdown = 0;
    int oldP1ChdHp = 0;
    int oldP1ChdFramesToRecover = 0;
    uint64_t oldGroundUd = 0;

    auto characterConfigs = globalConfigConsts->character_configs();
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        if (incomingUpsyncSnapshotReqs37Intime.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs37Intime[outerTimerRdfId];
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            reusedBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
            //shouldPrint = true;
        }

        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds37, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase37/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto& p1Cc = characterConfigs.at(p1Chd.species_id());
        auto& p2 = outerTimerRdf->players(1);
        auto& p2Chd = p2.chd();

        if (Idle1 == oldP1ChdState && Def1 == p1Chd.ch_state()) {
            firstDef1StartedRdfId = outerTimerRdfId;
        }
    
        if (0 != firstDef1StartedRdfId && firstDef1StartedRdfId <= outerTimerRdfId && Def1 == oldP1ChdState) {
            if (0 == firstDef1AtkedStartedRdfId && oldP1ChdHp > p1Chd.hp()) {
                firstDef1AtkedStartedRdfId = outerTimerRdfId;
            }
        }

        if (Def1 == oldP1ChdState && 0 < p1Chd.def1_broken_rdf_countdown()) {
            firstDef1BrokenRdfId = outerTimerRdfId;
        }

        if (0 != firstDef1BrokenRdfId && firstDef1BrokenRdfId <= outerTimerRdfId && 0 < oldP1Def1BrokenRdfCountdown) {
            if (0 == firstDef1BrokenExtendedRdfId && oldP1ChdFramesToRecover < p1Chd.frames_to_recover()) {
                firstDef1BrokenExtendedRdfId = outerTimerRdfId;
            }
        }

        if (0 != firstDef1BrokenExtendedRdfId && firstDef1BrokenExtendedRdfId <= outerTimerRdfId && 0 < oldP1Def1BrokenRdfCountdown) {
            if (0 == firstDef1BrokenRecoveredRdfId && !atkedSet.count(p1Chd.ch_state()) && !noOpSet.count(p1Chd.ch_state())) {
                firstDef1BrokenRecoveredRdfId = outerTimerRdfId;
            }
        }

        if (0 != firstDef1BrokenRecoveredRdfId && firstDef1BrokenRecoveredRdfId <= outerTimerRdfId) {
            if (0 == secondDef1StartedRdfId && Def1 == p1Chd.ch_state()) {
                secondDef1StartedRdfId = outerTimerRdfId;
            }
        }

        if (0 != secondDef1StartedRdfId && secondDef1StartedRdfId <= outerTimerRdfId && Def1 == oldP1ChdState) {
            if (0 == backAtked1StartedRdfId && Atked1 == p1Chd.ch_state()) {
                backAtked1StartedRdfId = outerTimerRdfId;
            }
        }

        if (0 != backAtked1StartedRdfId && backAtked1StartedRdfId <= outerTimerRdfId && Atked1 == oldP1ChdState) {
            if (0 == thirdDef1StartedRdfId && Def1 == p1Chd.ch_state()) {
                thirdDef1StartedRdfId = outerTimerRdfId;
            }
        }

        if (0 != thirdDef1StartedRdfId && thirdDef1StartedRdfId <= outerTimerRdfId && Def1 == oldP1ChdState) {
            if (0 == thirdDef1EndedRdfId && Def1 != p1Chd.ch_state()) {
                thirdDef1EndedRdfId = outerTimerRdfId;
            }
        }
 
        if (0 != firstDef1BrokenRdfId && firstDef1BrokenRdfId <= outerTimerRdfId && (0 == firstDef1BrokenExtendedRdfId || outerTimerRdfId < firstDef1BrokenExtendedRdfId)) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase37/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", fr=" << p1Chd.frames_to_recover() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ", " << p1Chd.vel_z() << ")\n\tp2Chd hp=" << p2Chd.hp() << ", cs=" << p2Chd.ch_state() << ", fc=" << p2Chd.frames_in_ch_state() << ", q=(" << p2Chd.q_x() << ", " << p2Chd.q_y() << ", " << p2Chd.q_z() << ", " << p2Chd.q_w() << "), pos=(" << p2Chd.x() << ", " << p2Chd.y() << ", " << p2Chd.z() << "), vel=(" << p2Chd.vel_x() << ", " << p2Chd.vel_y() << ", " << p2Chd.vel_z() << ")" << std::endl;
        }

        if (0 != firstDef1StartedRdfId && firstDef1StartedRdfId <= outerTimerRdfId && (0 == firstDef1AtkedStartedRdfId || outerTimerRdfId < firstDef1AtkedStartedRdfId)) {
            JPH_ASSERT(CharacterState::Def1 == p1Chd.ch_state());
            JPH_ASSERT(0 >= p1Chd.frames_to_recover());
            JPH_ASSERT(p1Cc.default_def1_quota() == p1Chd.remaining_def1_quota());
            JPH_ASSERT(p1Cc.hp() == p1Chd.hp());
            JPH_ASSERT(0 >= p1Chd.damaged_hint_rdf_countdown());
        } else if (0 != firstDef1AtkedStartedRdfId && firstDef1AtkedStartedRdfId <= outerTimerRdfId && (0 == firstDef1BrokenRdfId || outerTimerRdfId < firstDef1BrokenRdfId)) {
            // i.e. "Def1Atked1" for animation
            JPH_ASSERT(CharacterState::Def1 == p1Chd.ch_state());
            if (firstDef1AtkedStartedRdfId == outerTimerRdfId) {
                JPH_ASSERT(0 < p1Chd.frames_to_recover());
                JPH_ASSERT(0 < p1Chd.damaged_hint_rdf_countdown());
            }
            JPH_ASSERT(p1Cc.default_def1_quota() == p1Chd.remaining_def1_quota()+1);
            JPH_ASSERT(p1Cc.hp() > p1Chd.hp());
        } else if (0 != firstDef1BrokenRdfId && firstDef1BrokenRdfId <= outerTimerRdfId && (0 == firstDef1BrokenExtendedRdfId || outerTimerRdfId < firstDef1BrokenExtendedRdfId)) {
            // i.e. "Def1Broken"
            JPH_ASSERT(0 < p1Chd.def1_broken_rdf_countdown());
            JPH_ASSERT(p1Chd.def1_broken_rdf_countdown() == p1Chd.frames_to_recover());
            JPH_ASSERT(atkedSet.count(p1Chd.ch_state()));
            if (firstDef1BrokenRdfId == outerTimerRdfId) {
                JPH_ASSERT(50 == p1Chd.frames_to_recover());
                JPH_ASSERT(0 < p1Chd.damaged_hint_rdf_countdown());
            }
            JPH_ASSERT(0 == p1Chd.remaining_def1_quota());
            JPH_ASSERT(p1Cc.hp() > p1Chd.hp());
        } else if (0 != firstDef1BrokenExtendedRdfId && firstDef1BrokenExtendedRdfId <= outerTimerRdfId && (0 == firstDef1BrokenRecoveredRdfId || outerTimerRdfId < firstDef1BrokenRecoveredRdfId)) {
            // i.e. "Def1Broken" extended due to being hit
            JPH_ASSERT(p1Chd.def1_broken_rdf_countdown() == p1Chd.frames_to_recover());
            if (firstDef1BrokenExtendedRdfId == outerTimerRdfId) {
                JPH_ASSERT(oldP1ChdFramesToRecover < p1Chd.frames_to_recover());
                JPH_ASSERT(0 < p1Chd.damaged_hint_rdf_countdown());
            }
            JPH_ASSERT(0 == p1Chd.remaining_def1_quota());
            JPH_ASSERT(p1Cc.hp() > p1Chd.hp());
        } else if (0 != firstDef1BrokenRecoveredRdfId && firstDef1BrokenRecoveredRdfId <= outerTimerRdfId && (0 == secondDef1StartedRdfId || outerTimerRdfId < secondDef1StartedRdfId)) {
            // i.e. "Def1Broken" ended
            JPH_ASSERT(Walking == p1Chd.ch_state() || Idle1 == p1Chd.ch_state());
            JPH_ASSERT(0 == p1Chd.frames_to_recover());
            JPH_ASSERT(0 == p1Chd.remaining_def1_quota());
            JPH_ASSERT(p1Cc.hp() > p1Chd.hp());
        } else if (0 != secondDef1StartedRdfId && secondDef1StartedRdfId <= outerTimerRdfId && (0 == backAtked1StartedRdfId || outerTimerRdfId < backAtked1StartedRdfId)) {
            // i.e. "Def1" started again
            JPH_ASSERT(CharacterState::Def1 == p1Chd.ch_state());
            JPH_ASSERT(0 == p1Chd.frames_to_recover());
            JPH_ASSERT(p1Cc.default_def1_quota() == p1Chd.remaining_def1_quota());
            JPH_ASSERT(p1Cc.hp() > p1Chd.hp());
        } else if (0 != backAtked1StartedRdfId && backAtked1StartedRdfId <= outerTimerRdfId && (0 == thirdDef1StartedRdfId || outerTimerRdfId < thirdDef1StartedRdfId)) {
            // In "Def1" but hit from behind
            JPH_ASSERT(CharacterState::Atked1 == p1Chd.ch_state());
            if (backAtked1StartedRdfId == outerTimerRdfId) {
                JPH_ASSERT(0 < p1Chd.frames_to_recover());
            }
            JPH_ASSERT(0 == p1Chd.remaining_def1_quota());
            JPH_ASSERT(p1Cc.hp() > p1Chd.hp());
        } else if (0 != thirdDef1StartedRdfId && thirdDef1StartedRdfId <= outerTimerRdfId && (0 == thirdDef1EndedRdfId || outerTimerRdfId < thirdDef1EndedRdfId)) {
            // Smooth transition back to "Def1"
            JPH_ASSERT(CharacterState::Def1 == p1Chd.ch_state());
            JPH_ASSERT(0 == p1Chd.frames_to_recover());
            JPH_ASSERT(p1Cc.default_def1_quota() == p1Chd.remaining_def1_quota());
            JPH_ASSERT(p1Cc.hp() > p1Chd.hp());
        } else if (0 != thirdDef1EndedRdfId && thirdDef1EndedRdfId <= outerTimerRdfId) {
            // i.e. "Def1" down again
            JPH_ASSERT(CharacterState::Idle1 == p1Chd.ch_state());
            JPH_ASSERT(0 == p1Chd.frames_to_recover());
            JPH_ASSERT(0 == p1Chd.remaining_def1_quota());
            JPH_ASSERT(p1Cc.hp() > p1Chd.hp());
        }
        
        oldGroundUd = p1Chd.ground_ud();
        oldP1ChdState = p1Chd.ch_state();
        oldP1ChdHp = p1Chd.hp();
        oldP1ChdFramesToRecover = p1Chd.frames_to_recover();
        oldP1Def1BrokenRdfCountdown = p1Chd.def1_broken_rdf_countdown();
        outerTimerRdfId++;
    }

    JPH_ASSERT(0 != firstDef1StartedRdfId);
    JPH_ASSERT(0 != firstDef1AtkedStartedRdfId);
    JPH_ASSERT(0 != firstDef1BrokenRdfId);
    JPH_ASSERT(0 != firstDef1BrokenExtendedRdfId);
    JPH_ASSERT(0 != firstDef1BrokenRecoveredRdfId);

    JPH_ASSERT(0 != secondDef1StartedRdfId);
    JPH_ASSERT(0 != backAtked1StartedRdfId);

    JPH_ASSERT(0 != thirdDef1StartedRdfId);
    JPH_ASSERT(0 != thirdDef1EndedRdfId);
    
    std::cout << "Passed TestCase37: Def1 till broken, broken extended and bullet from behind\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   
    return true;
}

bool runTestCase38(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest38Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;

    int firstOppoChUdCapturedRdfId = 0;
    int firstOppoChUdLostRdfId = 0;

    uint64_t oldNpc1LockingOnUd = 0;
    CharacterState oldNpc1ChState = InAirIdle1NoJump;
    
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds38, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }

        bool shouldPrint = false;
        int chaserRdfIdEd = outerTimerRdfId;

        FRONTEND_Step(reusedBattle);

        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        StepResult* outStepResult = reusedBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);

        const PlayerCharacterDownsync& p1 = outerTimerRdf->players(0);
        const CharacterDownsync& p1Chd = p1.chd();
        const uint64 p1Ud = APP_CalcPlayerUserData(p1.join_index());

        const NpcCharacterDownsync& npc1 = outerTimerRdf->npcs(0);
        const CharacterDownsync& npc1Chd = npc1.chd();
    
        if (0 == firstOppoChUdCapturedRdfId) {
            if (0 == oldNpc1LockingOnUd && p1Ud == npc1Chd.locking_on_ud()) {
                firstOppoChUdCapturedRdfId = outerTimerRdfId;
            } 
        } else if (0 == firstOppoChUdLostRdfId) {
            if (p1Ud == oldNpc1LockingOnUd && 0 == npc1Chd.locking_on_ud()) {
                firstOppoChUdLostRdfId = outerTimerRdfId;
            }
        }

        if (1 <= outerTimerRdfId && outerTimerRdfId < 120) {
            //shouldPrint = true;
        }

        if (120 <= outerTimerRdfId && outerTimerRdfId < 380) {
            //shouldPrint = true;
        }

        if (380 <= outerTimerRdfId && outerTimerRdfId < 1024) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase38/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", gud=" << p1Chd.ground_ud() << ", dir=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), ground_vel=(" << p1Chd.ground_vel_x() << ", " << p1Chd.ground_vel_y() << ")\n\tnpc1Chd hp=" << npc1Chd.hp() << ", cs=" << npc1Chd.ch_state() << ", fc=" << npc1Chd.frames_in_ch_state() << ", fr=" << npc1Chd.frames_to_recover() << ", dir=(" << npc1Chd.q_x() << ", " << npc1Chd.q_y() << ", " << npc1Chd.q_z() << ", " << npc1Chd.q_w() << "), pos=(" << npc1Chd.x() << ", " << npc1Chd.y() << "), vel=(" << npc1Chd.vel_x() << ", " << npc1Chd.vel_y() << "), cuedCmd=" << npc1.cached_cue_cmd() << ", locking_on_ud=" << npc1Chd.locking_on_ud() << std::endl;
        }

        oldNpc1LockingOnUd = npc1Chd.locking_on_ud();
        oldNpc1ChState = npc1Chd.ch_state();
        outerTimerRdfId++;
    }

    JPH_ASSERT(0 != firstOppoChUdCapturedRdfId);
    JPH_ASSERT(0 != firstOppoChUdLostRdfId);
    JPH_ASSERT(firstOppoChUdCapturedRdfId < firstOppoChUdLostRdfId);

    std::cout << "Passed TestCase38: Bat1 vision reaction\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    return true;
}

bool runTestCase39(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest39Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1440;
    int printIntervalRdfCnt = (1 << 2);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    int newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;

    int landingRdfId = 0;
    int groundToUpstairsTransitRdfId = 0;
    int upstairsToFlatTransitRdfId = 0;
    int flatToNStairsTransitRdfId = 0;
    int nStairsToSlipJumpableTransitRdfId = 0;
    int slipJumpableToNStairsTransitRdfId = 0;
    int nStairsToFlatTransitRdfId = 0;
    int flatToDownstairsTransitRdfId = 0;
    int downstairsToGroundTransitRdfId = 0;
    uint64_t oldGroundUd = 0;

    // Test terrain continuity.
    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds39, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto p1Ud = BaseBattleCollisionFilter::calcPlayerUserData(p1.join_index());

        bool shouldPrint = false;

        if (0 < outerTimerRdfId && 400 >= outerTimerRdfId) {
            //shouldPrint = true;
        }

        if (0 == groundToUpstairsTransitRdfId || outerTimerRdfId < groundToUpstairsTransitRdfId) {
            //shouldPrint = true;
        }

        if (0 != groundToUpstairsTransitRdfId && groundToUpstairsTransitRdfId <= outerTimerRdfId && (0 == upstairsToFlatTransitRdfId || outerTimerRdfId < upstairsToFlatTransitRdfId)) {
            //shouldPrint = true;
        }

        if (0 != flatToNStairsTransitRdfId && flatToNStairsTransitRdfId <= outerTimerRdfId && (0 == nStairsToSlipJumpableTransitRdfId || outerTimerRdfId < nStairsToSlipJumpableTransitRdfId)) {
            //shouldPrint = true;
        }

        if (0 != nStairsToFlatTransitRdfId && nStairsToFlatTransitRdfId <= outerTimerRdfId && (0 == flatToDownstairsTransitRdfId || outerTimerRdfId < flatToDownstairsTransitRdfId)) {
            //shouldPrint = true;
        }

        if (0 != flatToDownstairsTransitRdfId && flatToDownstairsTransitRdfId <= outerTimerRdfId && (0 == downstairsToGroundTransitRdfId || outerTimerRdfId < downstairsToGroundTransitRdfId)) {
            //shouldPrint = true;
        }

        if (0 != downstairsToGroundTransitRdfId && downstairsToGroundTransitRdfId <= outerTimerRdfId && outerTimerRdfId < loopRdfCnt) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase39/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud=" << p1Ud << ", hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), groundUd=" << p1Chd.ground_ud() << std::endl;
        }

        if (0 == oldGroundUd && 1 == p1Chd.ground_ud()) {
            landingRdfId = outerTimerRdfId;
        }
        
        if (1 == oldGroundUd && 5 == p1Chd.ground_ud()) {
            groundToUpstairsTransitRdfId = outerTimerRdfId;
        }

        if (5 == oldGroundUd && 2 == p1Chd.ground_ud()) {
            upstairsToFlatTransitRdfId = outerTimerRdfId;
        }

        if (2 == oldGroundUd && 4 == p1Chd.ground_ud()) {
            flatToNStairsTransitRdfId = outerTimerRdfId;
        }

        if (4 == oldGroundUd && 3 == p1Chd.ground_ud()) {
            nStairsToSlipJumpableTransitRdfId = outerTimerRdfId;
        }

        if (3 == oldGroundUd && 4 == p1Chd.ground_ud()) {
            slipJumpableToNStairsTransitRdfId = outerTimerRdfId;
        }

        if (4 == oldGroundUd && 2 == p1Chd.ground_ud()) {
            nStairsToFlatTransitRdfId = outerTimerRdfId;
        }

        if (2 == oldGroundUd && 5 == p1Chd.ground_ud()) {
            flatToDownstairsTransitRdfId = outerTimerRdfId;
        }

        if (5 == oldGroundUd && 1 == p1Chd.ground_ud()) {
            downstairsToGroundTransitRdfId = outerTimerRdfId;
        }

        if (0 != landingRdfId && landingRdfId <= outerTimerRdfId && (0 == groundToUpstairsTransitRdfId || outerTimerRdfId < groundToUpstairsTransitRdfId)) {
            JPH_ASSERT(Walking == p1Chd.ch_state());
            JPH_ASSERT(1 == p1Chd.ground_ud());
        } else if (0 != groundToUpstairsTransitRdfId && groundToUpstairsTransitRdfId <= outerTimerRdfId && (0 == upstairsToFlatTransitRdfId || outerTimerRdfId < upstairsToFlatTransitRdfId)) {
            // Walked up onto p-type stairs
            JPH_ASSERT(Walking == p1Chd.ch_state());
            JPH_ASSERT(5 == p1Chd.ground_ud());
        } else if (0 != upstairsToFlatTransitRdfId && upstairsToFlatTransitRdfId <= outerTimerRdfId && (0 == flatToNStairsTransitRdfId || outerTimerRdfId < flatToNStairsTransitRdfId)) {
            // Walked up to the regular barrier as top-right ceiling
            JPH_ASSERT(Walking == p1Chd.ch_state());
            JPH_ASSERT(2 == p1Chd.ground_ud());
        } else if (0 != flatToNStairsTransitRdfId && flatToNStairsTransitRdfId <= outerTimerRdfId && (0 == nStairsToSlipJumpableTransitRdfId || outerTimerRdfId < nStairsToSlipJumpableTransitRdfId)) {
            // Turned around and walked onto the n-type stairs
            JPH_ASSERT(Walking == p1Chd.ch_state());
            JPH_ASSERT(4 == p1Chd.ground_ud());
        } else if (0 != nStairsToSlipJumpableTransitRdfId && nStairsToSlipJumpableTransitRdfId <= outerTimerRdfId && (0 == slipJumpableToNStairsTransitRdfId || outerTimerRdfId < slipJumpableToNStairsTransitRdfId)) {
            // Walked onto to the regular slip-jumpable, including a turn-around
            JPH_ASSERT(Walking == p1Chd.ch_state());
            JPH_ASSERT(3 == p1Chd.ground_ud());
        } else if (0 != slipJumpableToNStairsTransitRdfId && slipJumpableToNStairsTransitRdfId <= outerTimerRdfId && (0 == nStairsToFlatTransitRdfId || outerTimerRdfId < nStairsToFlatTransitRdfId)) {
            // Walked back to the n-type stairs
            JPH_ASSERT(Walking == p1Chd.ch_state());
            JPH_ASSERT(4 == p1Chd.ground_ud());
        } else if (0 != nStairsToFlatTransitRdfId && nStairsToFlatTransitRdfId <= outerTimerRdfId && (0 == flatToDownstairsTransitRdfId || outerTimerRdfId < flatToDownstairsTransitRdfId)) {
            // Walked back to the regular barrier as top-right ceiling
            JPH_ASSERT(Walking == p1Chd.ch_state());
            JPH_ASSERT(2 == p1Chd.ground_ud());
        } else if (0 != flatToDownstairsTransitRdfId && flatToDownstairsTransitRdfId <= outerTimerRdfId && (0 == downstairsToGroundTransitRdfId || outerTimerRdfId < downstairsToGroundTransitRdfId)) {
            // Walked onto the p-type stairs and preparing for going downstairs
            JPH_ASSERT(5 == p1Chd.ground_ud());
        } else if (0 != downstairsToGroundTransitRdfId && downstairsToGroundTransitRdfId <= outerTimerRdfId && outerTimerRdfId < 1039) {
            JPH_ASSERT(1 == p1Chd.ground_ud());
        }
        oldGroundUd = p1Chd.ground_ud();
        outerTimerRdfId++;
    }

    JPH_ASSERT(0 != landingRdfId);
    JPH_ASSERT(0 != groundToUpstairsTransitRdfId);
    JPH_ASSERT(0 != upstairsToFlatTransitRdfId);
    JPH_ASSERT(0 != flatToNStairsTransitRdfId);
    JPH_ASSERT(0 != nStairsToSlipJumpableTransitRdfId);
    JPH_ASSERT(0 != slipJumpableToNStairsTransitRdfId);
    JPH_ASSERT(0 != nStairsToFlatTransitRdfId);
    JPH_ASSERT(0 != flatToDownstairsTransitRdfId);
    JPH_ASSERT(0 != downstairsToGroundTransitRdfId);

    std::cout << "Passed TestCase39: Basic stairs mechanics\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

bool runTestCase40(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest40Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1440;
    int printIntervalRdfCnt = (1 << 2);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    int newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;

    int landingRdfId = 0;
    int groundToUpstairsTransitRdfId = 0;
    int upstairsToFlatTransitRdfId = 0;
    int flatToDownstairsTransitRdfId = 0;
    int downstairsToGroundTransitRdfId = 0;
    int groundToStairsPTransitRdfId = 0;
    int starisPJumpRdfId = 0;
    int stairsPToFlatTransitRdfId = 0;
    uint64_t oldGroundUd = 0;

    // Test terrain continuity.
    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds40, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto p1Ud = BaseBattleCollisionFilter::calcPlayerUserData(p1.join_index());

        bool shouldPrint = false;

        if (0 != landingRdfId && landingRdfId <= outerTimerRdfId && (0 == groundToUpstairsTransitRdfId || outerTimerRdfId < groundToUpstairsTransitRdfId)) {
            //shouldPrint = true;
        }

        if (0 != groundToUpstairsTransitRdfId && groundToUpstairsTransitRdfId <= outerTimerRdfId && (0 == upstairsToFlatTransitRdfId || outerTimerRdfId < upstairsToFlatTransitRdfId)) {
            //shouldPrint = true;
        }

        if (0 != upstairsToFlatTransitRdfId && upstairsToFlatTransitRdfId <= outerTimerRdfId && (0 == groundToStairsPTransitRdfId || outerTimerRdfId < groundToStairsPTransitRdfId)) {
            //shouldPrint = true;
        }

        if (0 != groundToStairsPTransitRdfId && groundToStairsPTransitRdfId <= outerTimerRdfId && outerTimerRdfId < loopRdfCnt) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase40/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud=" << p1Ud << ", hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), groundUd=" << p1Chd.ground_ud() << std::endl;
        }
        
        if (0 == oldGroundUd && 1 == p1Chd.ground_ud()) {
            landingRdfId = outerTimerRdfId;
        }

        if (1 == oldGroundUd && 3 == p1Chd.ground_ud()) {
            groundToUpstairsTransitRdfId = outerTimerRdfId;
        }

        if (3 == oldGroundUd && 2 == p1Chd.ground_ud()) {
            upstairsToFlatTransitRdfId = outerTimerRdfId;
        }

        if (2 == oldGroundUd && 3 == p1Chd.ground_ud()) {
            flatToDownstairsTransitRdfId = outerTimerRdfId;
        }

        if (3 == oldGroundUd && 1 == p1Chd.ground_ud()) {
            downstairsToGroundTransitRdfId = outerTimerRdfId;
        }

        if (1 == oldGroundUd && 5 == p1Chd.ground_ud()) {
            groundToStairsPTransitRdfId = outerTimerRdfId;
        }

        if (5 == oldGroundUd && 4 == p1Chd.ground_ud()) {
            stairsPToFlatTransitRdfId = outerTimerRdfId;
        }

        if (0 != landingRdfId && landingRdfId <= outerTimerRdfId && (0 == groundToUpstairsTransitRdfId || outerTimerRdfId < groundToUpstairsTransitRdfId)) {
            JPH_ASSERT(Walking == p1Chd.ch_state());
            JPH_ASSERT(1 == p1Chd.ground_ud());
        } else if (0 != groundToUpstairsTransitRdfId && groundToUpstairsTransitRdfId <= outerTimerRdfId && (0 == upstairsToFlatTransitRdfId || outerTimerRdfId < upstairsToFlatTransitRdfId)) {
            JPH_ASSERT(Walking == p1Chd.ch_state());
            JPH_ASSERT(3 == p1Chd.ground_ud());
        } else if (0 != upstairsToFlatTransitRdfId && upstairsToFlatTransitRdfId <= outerTimerRdfId && (0 == flatToDownstairsTransitRdfId || outerTimerRdfId < flatToDownstairsTransitRdfId)) {
            JPH_ASSERT(Walking == p1Chd.ch_state());
            JPH_ASSERT(2 == p1Chd.ground_ud());
        } else if (0 != flatToDownstairsTransitRdfId && flatToDownstairsTransitRdfId <= outerTimerRdfId && (0 == downstairsToGroundTransitRdfId || outerTimerRdfId < downstairsToGroundTransitRdfId)) {
            JPH_ASSERT(Walking == p1Chd.ch_state());
            JPH_ASSERT(3 == p1Chd.ground_ud());
        } else if (0 != downstairsToGroundTransitRdfId && downstairsToGroundTransitRdfId <= outerTimerRdfId && (0 == groundToStairsPTransitRdfId || outerTimerRdfId < groundToStairsPTransitRdfId)) {
            JPH_ASSERT(Walking == p1Chd.ch_state());
            JPH_ASSERT(1 == p1Chd.ground_ud());
        } else if (0 != groundToStairsPTransitRdfId && groundToStairsPTransitRdfId <= outerTimerRdfId && (0 == stairsPToFlatTransitRdfId || outerTimerRdfId < stairsPToFlatTransitRdfId)) {
            bool continuityCondition1 = (5 == p1Chd.ground_ud());
            bool continuityCondition2 = (InAirIdle1ByJump == p1Chd.ch_state());
            JPH_ASSERT(continuityCondition1 || continuityCondition2);
        } else if (0 != stairsPToFlatTransitRdfId && stairsPToFlatTransitRdfId <= outerTimerRdfId && outerTimerRdfId < loopRdfCnt) {
            JPH_ASSERT(4 == p1Chd.ground_ud());
        }
        oldGroundUd = p1Chd.ground_ud();
        outerTimerRdfId++;
    }

    JPH_ASSERT(0 != landingRdfId);
    JPH_ASSERT(0 != groundToUpstairsTransitRdfId);
    JPH_ASSERT(0 != upstairsToFlatTransitRdfId);
    JPH_ASSERT(0 != flatToDownstairsTransitRdfId);
    JPH_ASSERT(0 != downstairsToGroundTransitRdfId);
    JPH_ASSERT(0 != groundToStairsPTransitRdfId);
    JPH_ASSERT(0 != stairsPToFlatTransitRdfId);

    std::cout << "Passed TestCase40: Basic regular slope mechanics\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

bool runTestCase41(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest41Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 2);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    int newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;

    int landingRdfId = 0;
    uint64_t oldGroundUd = 0;

    int npcAwakenedRdfId = 0;
    CharacterState npcOldChState = CharacterState::Dimmed;

    int frontDoorOpenRdfId = 0;
    int frontDoorCloseRdfId = 0;
    int frontDoorOpenAgainRdfId = 0;
    TrapState frontDoorOldState = TrapState::TpIdle;

    int backDoorOpenRdfId = 0;
    TrapState backDoorOldState = TrapState::TpIdle;

    // Test terrain continuity.
    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds41, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto p1Ud = BaseBattleCollisionFilter::calcPlayerUserData(p1.join_index());

        auto& npc1 = outerTimerRdf->npcs(0);
        auto& npc1Chd = npc1.chd();
        auto npc1Ud = BaseBattleCollisionFilter::calcPlayerUserData(npc1.id());

        auto& trap1 = outerTimerRdf->dynamic_traps(0);
        auto trap1Ud = BaseBattleCollisionFilter::calcPlayerUserData(trap1.id());
        auto& trap2 = outerTimerRdf->dynamic_traps(1);
        auto trap2Ud = BaseBattleCollisionFilter::calcPlayerUserData(trap2.id());

        auto& tr1 = outerTimerRdf->triggers(0);
        auto tr1Ud = BaseBattleCollisionFilter::calcPlayerUserData(tr1.id());
        auto& tr2 = outerTimerRdf->triggers(1);
        auto tr2Ud = BaseBattleCollisionFilter::calcPlayerUserData(tr2.id());
        auto& tr3 = outerTimerRdf->triggers(2);
        auto tr3Ud = BaseBattleCollisionFilter::calcPlayerUserData(tr3.id());
        auto& tr4 = outerTimerRdf->triggers(3);
        auto tr4Ud = BaseBattleCollisionFilter::calcPlayerUserData(tr4.id());
        auto& tr5 = outerTimerRdf->triggers(4);
        auto tr5Ud = BaseBattleCollisionFilter::calcPlayerUserData(tr5.id());
        
        if (0 == npcAwakenedRdfId && 0 < outerTimerRdf->npc_count()) {
            if (Dimmed == npcOldChState && Awaking == npc1Chd.ch_state()) {
                npcAwakenedRdfId = outerTimerRdfId;
            }
        }

        if (0 == frontDoorOpenRdfId) {
            if (TpIdle == frontDoorOldState && TpDeactivated == trap1.trap_state()) {
                frontDoorOpenRdfId = outerTimerRdfId;
            }
        } else if (0 == frontDoorCloseRdfId) {
            if (TpDeactivated == frontDoorOldState && TpActivated == trap1.trap_state()) {
                frontDoorCloseRdfId = outerTimerRdfId;
            }
        } else {
            if (0 == backDoorOpenRdfId) {
                if (TpIdle == backDoorOldState && TpDeactivated == trap2.trap_state()) {
                    backDoorOpenRdfId = outerTimerRdfId;
                }
            }
            
            if (0 == frontDoorOpenAgainRdfId) {
                if (TpActivated == frontDoorOldState && TpDeactivated == trap1.trap_state()) {
                    frontDoorOpenAgainRdfId = outerTimerRdfId;
                }
            }
        }

        bool shouldPrint = false;
        if (0 != frontDoorCloseRdfId && frontDoorCloseRdfId <= outerTimerRdfId && outerTimerRdfId < loopRdfCnt) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase41/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud=" << p1Ud << ", hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ")\n\tnpc1Chd ud=" << npc1Ud << ", hp=" << npc1Chd.hp() << ", cs=" << npc1Chd.ch_state() << ", fc=" << npc1Chd.frames_in_ch_state() << ", q=(" << npc1Chd.q_x() << ", " << npc1Chd.q_y() << ", " << npc1Chd.q_z() << ", " << npc1Chd.q_w() << "), pos=(" << npc1Chd.x() << ", " << npc1Chd.y() << ", " << npc1Chd.z() << "), vel=(" << npc1Chd.vel_x() << ", " << npc1Chd.vel_y() << "), ccmd=" << npc1.cached_cue_cmd() << ", lockingOnUd=" << npc1Chd.locking_on_ud() << std::endl;
        }
        
        if (0 == oldGroundUd && 1 == p1Chd.ground_ud()) {
            landingRdfId = outerTimerRdfId;
        }

        /*
        [WARNING] Only assert on "npcs(0)" while it is a LIVE slot ("npc_count" > 0): once the boss dies and is shifted
        out, slot 0 is only the terminating tail slot whose chd is "don't care" -- its stale content depends on ring reuse.
        */
        if (0 < outerTimerRdf->npc_count()) {
            if (npcAwakenedRdfId > outerTimerRdfId) {
                JPH_ASSERT(Dimmed == npc1Chd.ch_state());
            } else if (0 != npcAwakenedRdfId && npcAwakenedRdfId <= outerTimerRdfId && outerTimerRdfId < 189) {
                JPH_ASSERT(Awaking == npc1Chd.ch_state());
                JPH_ASSERT((outerTimerRdfId-npcAwakenedRdfId) == npc1Chd.frames_in_ch_state());
            } else if (0 != npcAwakenedRdfId && 190 < outerTimerRdfId) {
                JPH_ASSERT(Dimmed != npc1Chd.ch_state() && Awaking != npc1Chd.ch_state());
            }
        }

        if (0 != frontDoorCloseRdfId && frontDoorCloseRdfId <= outerTimerRdfId && (0 == frontDoorOpenAgainRdfId || outerTimerRdfId < frontDoorOpenAgainRdfId)) {
            JPH_ASSERT(TpActivated == trap1.trap_state());
        }

        oldGroundUd = p1Chd.ground_ud();

        npcOldChState = npc1Chd.ch_state();

        frontDoorOldState = trap1.trap_state();
        backDoorOldState = trap2.trap_state();

        outerTimerRdfId++;
    }

    JPH_ASSERT(0 != landingRdfId);
    JPH_ASSERT(0 != npcAwakenedRdfId);
    
    JPH_ASSERT(0 != frontDoorOpenRdfId);
    JPH_ASSERT(0 != frontDoorCloseRdfId);
    JPH_ASSERT(0 != frontDoorOpenAgainRdfId);

    JPH_ASSERT(0 != backDoorOpenRdfId);

    JPH_ASSERT(frontDoorOpenAgainRdfId == backDoorOpenRdfId+1);

    std::cout << "Passed TestCase41: Boss door transition\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

bool runTestCase42(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest42Data(initializerMapData, hulls, theAllocator);
    seedAirMobilityClaims(initializerMapData, /*airJump=*/true, /*airDash=*/false);  // asserts the air-jump quota
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;

    int firstLandingRdfId = 0;
    int airJumpRdfId = 0;
    int secondLandingRdfId = 0;
    int thirdLandingRdfId = 0;
    int firstDiverImpactUseRdfId = 0;
    int secondDiverImpactUseRdfId = 0;
    uint64_t oldGroundUd = 0;
    CharacterState oldChState = CharacterState::InAirIdle1NoJump;
    int diverImpactCooldownRdfCnt = 0;
    bool cooledDownAndTransited = false;
   
    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds42, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase42/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        
        auto& npc1 = outerTimerRdf->npcs(0);
        auto& npc1Chd = npc1.chd();

        int bulletCount = outerTimerRdf->bullet_count();

        if (0 == airJumpRdfId) {
            if (InAirIdle2ByJump != oldChState && InAirIdle2ByJump == p1Chd.ch_state()) {
                airJumpRdfId = outerTimerRdfId;
            }
        }

        if (0 == firstLandingRdfId) {
            if (0 == oldGroundUd && 0 != p1Chd.ground_ud()) {
                firstLandingRdfId = outerTimerRdfId;
            }
        } else if (0 == secondLandingRdfId) {
            if (0 == oldGroundUd && 0 != p1Chd.ground_ud()) {
                secondLandingRdfId = outerTimerRdfId;
            }
        } else if (0 == thirdLandingRdfId) {
            if (0 == oldGroundUd && 0 != p1Chd.ground_ud()) {
                thirdLandingRdfId = outerTimerRdfId;
            }
        }

        if (0 == firstDiverImpactUseRdfId) {
            if (Atk7 != oldChState && Atk7 == p1Chd.ch_state()) {
                firstDiverImpactUseRdfId = outerTimerRdfId;
            }
        } else if (0 == secondDiverImpactUseRdfId) {
            if (Atk7 != oldChState && Atk7 == p1Chd.ch_state()) {
                secondDiverImpactUseRdfId = outerTimerRdfId;
            }
        }

        if (200 <= outerTimerRdfId && outerTimerRdfId <= 300) {
            //shouldPrint = true;
        }

        if (0 != firstDiverImpactUseRdfId && firstDiverImpactUseRdfId <= outerTimerRdfId && (0 == secondLandingRdfId || outerTimerRdfId < secondLandingRdfId)) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase42/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), groundUd=" << p1Chd.ground_ud() << "\n\tnpc1Chd hp = " << npc1Chd.hp() << ", cs = " << npc1Chd.ch_state() << ", fc = " << npc1Chd.frames_in_ch_state() << ", q = (" << npc1Chd.q_x() << ", " << npc1Chd.q_y() << ", " << npc1Chd.q_z() << ", " << npc1Chd.q_w() << "), pos = (" << npc1Chd.x() << ", " << npc1Chd.y() << ", " << npc1Chd.z() << "), vel = (" << npc1Chd.vel_x() << ", " << npc1Chd.vel_y() << "), ccmd = " << npc1.cached_cue_cmd() << std::endl;
        }

        if (0 != firstLandingRdfId) {
            if (outerTimerRdfId == 1 + firstLandingRdfId) {
                JPH_ASSERT(1 == p1Chd.remaining_air_jump_quota());
            }
        }

        if (0 != firstDiverImpactUseRdfId) {
            if (outerTimerRdfId == 1 + firstDiverImpactUseRdfId) {
                JPH_ASSERT(0 == p1Chd.remaining_air_jump_quota());
            }
        }

        if (0 != secondLandingRdfId && outerTimerRdfId >= secondLandingRdfId && (0 == secondDiverImpactUseRdfId || outerTimerRdfId < secondDiverImpactUseRdfId)) {
            if (outerTimerRdfId == 1 + secondLandingRdfId) {
                JPH_ASSERT(1 == p1Chd.remaining_air_jump_quota());
            }

            if (CharacterState::Atk7 == p1Chd.ch_state()) {
                int p1ExpectedAdditionalFc = outerTimerRdfId - secondLandingRdfId;
                const Skill* skill = nullptr;
                const BulletConfig* bulletConfig = nullptr;
                uint32_t p1ChdDiverSkillId = p1Chd.active_skill_id();
                int p1ChdDiverHit = 1; // Magic constant here for simplicity
                reusedBattle->FindBulletConfig(p1ChdDiverSkillId, p1ChdDiverHit, skill, bulletConfig, globalConfigConsts->skill_configs());
                JPH_ASSERT(nullptr != skill && nullptr != bulletConfig);
                int p1ExpectedFramesToRecover = skill->recovery_frames() - (bulletConfig->startup_frames() + bulletConfig->active_frames()) - p1ExpectedAdditionalFc;
                JPH_ASSERT(bulletConfig->startup_frames() + bulletConfig->active_frames() + p1ExpectedAdditionalFc == p1Chd.frames_in_ch_state());
                JPH_ASSERT(p1ExpectedFramesToRecover == p1Chd.frames_to_recover());
                JPH_ASSERT(1 == bulletCount);
                ++diverImpactCooldownRdfCnt;
            } else {
                JPH_ASSERT(Idle1 == p1Chd.ch_state() || Walking == p1Chd.ch_state() || InAirIdle1ByJump == p1Chd.ch_state() || InAirIdle2ByJump == p1Chd.ch_state());
                JPH_ASSERT(0 == bulletCount || 1 == bulletCount);
                if (1 == bulletCount) {
                    const Bullet& bl = outerTimerRdf->bullets(0);
                    JPH_ASSERT(Vanishing == bl.bl_state());
                }
                JPH_ASSERT(globalPrimitiveConsts->no_skill() == p1Chd.active_skill_id());
                JPH_ASSERT(globalPrimitiveConsts->no_skill_hit() == p1Chd.active_skill_hit());
                cooledDownAndTransited = true;
            }
        }

        oldGroundUd = p1Chd.ground_ud();
        oldChState = p1Chd.ch_state();

        outerTimerRdfId++;
    }

    JPH_ASSERT(0 < airJumpRdfId);
    JPH_ASSERT(0 < firstDiverImpactUseRdfId);
    JPH_ASSERT(airJumpRdfId < firstDiverImpactUseRdfId);
    JPH_ASSERT(0 < diverImpactCooldownRdfCnt);
    JPH_ASSERT(cooledDownAndTransited);
    JPH_ASSERT(0 != firstLandingRdfId);
    JPH_ASSERT(0 != secondLandingRdfId);
    JPH_ASSERT(firstDiverImpactUseRdfId < secondLandingRdfId);
    JPH_ASSERT(0 != secondDiverImpactUseRdfId);
    JPH_ASSERT(0 != thirdLandingRdfId);
    JPH_ASSERT(secondDiverImpactUseRdfId < thirdLandingRdfId);

    std::cout << "Passed TestCase42: BladeGirl skill - GroundImpact\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   

    return true;
}

bool runTestCase43(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest43Data(initializerMapData, hulls, theAllocator);
    seedAirMobilityClaims(initializerMapData, /*airJump=*/true, /*airDash=*/false);  // asserts the air-jump quota
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 5);

    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    int timerRdfId = -1, toGenIfdId = -1, localRequiredIfdId = -1; // shared 
    int chaserRdfIdLowerBound = -1, oldLcacIfdId = -1, newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0;

    int firstLandingRdfId = 0;
    int secondLandingRdfId = 0;
    int brickFirstDamagedRdfId = 0;
    int brickBrokenRdfId = 0;
    int brickDisappearedRdfId = 0;
    uint64_t oldGroundUd = 0;
    CharacterState oldChState = CharacterState::InAirIdle1NoJump;
    TrapState oldBrickState = TrapState::TpIdle;
    int oldBrickHp = 14;
    int origTrapCount = 2;
    int oldTrapCount = origTrapCount;

    while (loopRdfCnt > outerTimerRdfId) {
        bool shouldPrint = false;
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds43, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase43/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();

        auto& tp1 = outerTimerRdf->dynamic_traps(0);
        auto& tp2 = outerTimerRdf->dynamic_traps(1);
        
        int bulletCount = outerTimerRdf->bullet_count();
        int trapCount = outerTimerRdf->dynamic_trap_count();

        if (0 == firstLandingRdfId) {
            if (0 == oldGroundUd && 0 != p1Chd.ground_ud()) {
                firstLandingRdfId = outerTimerRdfId;
            }
        } else if (0 == secondLandingRdfId) {
            if (0 == oldGroundUd && 0 != p1Chd.ground_ud()) {
                secondLandingRdfId = outerTimerRdfId;
            }
        }

        if (oldBrickHp != tp2.hp()) {
            if (0 == brickFirstDamagedRdfId) {
                brickFirstDamagedRdfId = outerTimerRdfId;
            }
        }

        if (0 == brickBrokenRdfId) {
            if (TpDead != oldBrickState && TpDead == tp2.trap_state()) {
                brickBrokenRdfId = outerTimerRdfId;
            }
        }

        if (0 != firstLandingRdfId && firstLandingRdfId < outerTimerRdfId) {
            //shouldPrint = true;
        }

        if (0 != secondLandingRdfId && secondLandingRdfId < outerTimerRdfId) {
            //shouldPrint = true;
        }

        if (shouldPrint) {
            std::cout << "TestCase43/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << ", " << p1Chd.z() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), groundUd=" << p1Chd.ground_ud() << std::endl;
        }

        if (0 == brickDisappearedRdfId) {
            if (trapCount != oldTrapCount) {
                JPH_ASSERT(origTrapCount-1 == trapCount);
                brickDisappearedRdfId = outerTimerRdfId;
            }
        }

        if (0 != firstLandingRdfId) {
            if (outerTimerRdfId == 1 + firstLandingRdfId) {
                JPH_ASSERT(1 == p1Chd.remaining_air_jump_quota());
            } else if (0 == secondLandingRdfId && 10 + firstLandingRdfId < outerTimerRdfId && outerTimerRdfId < 20 + firstLandingRdfId) {
                JPH_ASSERT(0 < p1Chd.vel_y());
                JPH_ASSERT(tp1.y() < p1Chd.y());
            }

            if (0 != secondLandingRdfId) {
                JPH_ASSERT(1 == p1Chd.ground_ud());
            }
        }

        if (0 != brickBrokenRdfId) {
            if (origTrapCount == trapCount) {
                JPH_ASSERT(TpDead == tp2.trap_state());
            } else {
                JPH_ASSERT(origTrapCount-1 == trapCount);
            }
        }

        oldGroundUd = p1Chd.ground_ud();
        oldChState = p1Chd.ch_state();
        oldBrickHp = tp2.hp();
        oldBrickState = tp2.trap_state();
        oldTrapCount = trapCount;

        outerTimerRdfId++;
    }

    JPH_ASSERT(0 != brickFirstDamagedRdfId);
    JPH_ASSERT(0 != brickBrokenRdfId);
    JPH_ASSERT(0 != brickDisappearedRdfId);
    JPH_ASSERT(brickFirstDamagedRdfId < brickBrokenRdfId);
    JPH_ASSERT(brickBrokenRdfId < brickDisappearedRdfId);
    std::cout << "Passed TestCase43: Spring trap and brick trap\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();   

    return true;
}

bool runTestCase44(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest44Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = 1024;
    int printIntervalRdfCnt = (1 << 2);
    int printIntervalRdfCntMinus1 = printIntervalRdfCnt - 1;
    auto characterConfigs = globalConfigConsts->character_configs();
    jtshared::RenderFrame* outRdf = google::protobuf::Arena::Create<RenderFrame>(theAllocator);
    int newLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    int newChaserRdfId = 0, newReferenceBattleChaserRdfId = 0;
    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds44, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto& p1ChConfig = characterConfigs.at(p1Chd.species_id());
        auto p1Ud = BaseBattleCollisionFilter::calcPlayerUserData(p1.join_index());
        auto bulletCount = outerTimerRdf->bullet_count();
        bool shouldPrint = false;

        auto& tp1 = outerTimerRdf->dynamic_traps(0);
        auto tp1Ud = BaseBattleCollisionFilter::calcTrapUserData(tp1.id());

        if (400 < outerTimerRdfId && loopRdfCnt >= outerTimerRdfId) {
            //shouldPrint = true;
        }

        if (p1Chd.hp() < p1ChConfig.hp()) {
            //shouldPrint = true;
        }
        
        if (shouldPrint) {
            std::cout << "TestCase44/outerTimerRdfId=" << outerTimerRdfId << "\n\tp1Chd ud=" << p1Ud << ", hp=" << p1Chd.hp() << ", cs=" << p1Chd.ch_state() << ", fc=" << p1Chd.frames_in_ch_state() << ", q=(" << p1Chd.q_x() << ", " << p1Chd.q_y() << ", " << p1Chd.q_z() << ", " << p1Chd.q_w() << "), pos=(" << p1Chd.x() << ", " << p1Chd.y() << "), vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << "), groundUd=" << p1Chd.ground_ud() << "\n\ttrap1 ud=" << tp1Ud << ", pos=(" << tp1.x() << ", " << tp1.y() << "), vel=(" << tp1.vel_x() << ", " << tp1.vel_y() << ")" << std::endl;
        }
        int p1Hp = p1Chd.hp();

        if (2 <= outerTimerRdfId) {
            JPH_ASSERT(2 <= bulletCount);
        }

        if (tp1Ud == p1Chd.ground_ud()) {
            JPH_ASSERT(p1Hp + 2*8 <= p1ChConfig.hp());
        }
        
        if (outerTimerRdfId+5 >= loopRdfCnt) {
            JPH_ASSERT(102 == p1Hp);
        }

        outerTimerRdfId++;
    }

    std::cout << "Passed TestCase44: Terrain spike\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

/*
========================================= "BulletConfig.hopper_missile" test cases =========================================

"PbSkills.HopperMissileDemo" has TWO hits which these test cases use directly:
- "hits[0]": "hopper_missile" + "missile_angular_speed" + the whole "missile_vision_*" cone, i.e. VISION-GUIDED;
- "hits[1]": the same bullet WITHOUT any "missile_vision_*" field, i.e. the "no vision" fallback which merely traces its emission-time "target_ud".

Shared geometry: one flat floor whose TOP is at y == 100.
- The "BountyHunter" player stands far left and only provides the bullet's "offender_ud"; the bullet itself is pre-populated into the start "RenderFrame", hence no input/pattern plumbing is needed.
- The "HeadQuarter1" NPC ("Speed == 0" && "HasVisionReaction == false", hence it neither moves nor reacts) stands on the floor as the only damageable target.
- The bullet starts in the air with a PURELY HORIZONTAL velocity (+X), i.e. it can only ever reach the NPC by HOMING (its straight path passes 200+ px above the NPC's head).
*/
enum HopperMissileScenario {
    // No initial "target_ud" and the NPC is inside the bullet's vision cone: it must be ACQUIRED by the narrow phase query, then the bullet must curve onto it and damage it.
    HMS_VisionAcquire = 0,
    // An initial "target_ud" which sits OUTSIDE the bullet's vision cone: it must be DROPPED, and the bullet must then fly straight past the NPC without damaging it.
    HMS_VisionDropOutOfCone = 1,
    // "hits[1]" has no vision configured, and the same far-away target must be KEPT (i.e. the option-1 fallback) so that the bullet still curves onto it and damages it.
    HMS_NoVisionTrace = 2,
};

uint32_t findHopperMissileDemoSkillId() {
    for (auto& [candSkillId, candSkill] : globalConfigConsts->skill_configs()) {
        if (2 <= candSkill.hits_size() && candSkill.hits(0).hopper_missile() && candSkill.hits(0).has_missile_angular_speed()) {
            return candSkillId;
        }
    }
    std::cerr << "HopperMissile/Couldn't find the 'hopper_missile' demo skill, is 'PbSkills.HopperMissileDemo' missing?" << std::endl;
    exit(1);
}

RenderFrame* mockHopperMissileStartRdf(const HopperMissileScenario scenario, google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    int activeSkillHit = 1;
    bool withInitTarget = false;
    float missileX = -400.0f, npcX = 0.0f;
    const float missileY = 400.0f;
    switch (scenario) {
    case HMS_VisionAcquire:
        // "target_ud" is left empty on purpose: only the bullet's own vision cone can acquire the NPC.
        break;
    case HMS_VisionDropOutOfCone:
        /*
        [WARNING] The NPC MUST stay behind the bullet for the whole flight: "stepHopperMissileHoming" re-searches once per 32 rdf, hence a merely "far ahead" target would inevitably be re-acquired as the bullet closes in, which is NOT what this scenario wants to test.
        */
        withInitTarget = true;
        npcX = -1000.0f;
        break;
    case HMS_NoVisionTrace:
        withInitTarget = true;
        activeSkillHit = 2; // the lock-only variant
        break;
    }

    auto characterConfigs = globalConfigConsts->character_configs();

    // The player only provides "Bullet.offender_ud"; it never fires anything in these test cases.
    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-1600);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    // The target: "HeadQuarter1" is a static, vision-less character config, hence it neither walks away nor fights back.
    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NIdle);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.headquarter1();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(npcX);
    npcCh1->set_y(100);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(0);
    npcCh1->set_q_y(0);
    npcCh1->set_q_z(0);
    npcCh1->set_q_w(1);
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(2);

    auto bl1 = startRdf->mutable_bullets(0);
    bl1->set_id(bulletIdCounter++);
    bl1->set_skill_id(findHopperMissileDemoSkillId());
    bl1->set_active_skill_hit(activeSkillHit);
    bl1->set_bl_state(BulletState::Active);
    bl1->set_frames_in_bl_state(0);
    bl1->set_x(missileX);
    bl1->set_y(missileY);
    bl1->set_z(0);
    bl1->set_q_x(0);
    bl1->set_q_y(0);
    bl1->set_q_z(0);
    bl1->set_q_w(1);
    // "6.0f * BATTLE_DYNAMICS_FPS", i.e. the demo bullet's "Speed" -- "stepHopperMissileHoming" preserves this magnitude.
    bl1->set_vel_x(360.0f);
    bl1->set_vel_y(0);
    bl1->set_vel_z(0);
    bl1->set_team_id(1);
    bl1->set_offender_ud(APP_CalcPlayerUserData(player1->join_index()));
    bl1->set_originated_render_frame_id(startRdf->id());
    if (withInitTarget) {
        bl1->set_target_ud(APP_CalcNpcUserData(npc1->id()));
    }

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_bullet_count(bulletIdCounter - 1);

    startRdf->set_pickable_id_counter(pickableIdCounter);

    return startRdf;
}

void initHopperMissileTestData(WsReq* initializerMapData, const HopperMissileScenario scenario, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockHopperMissileStartRdf(scenario, theAllocator);
    std::vector<std::vector<float>> hopperMissileHulls = {
        // One flat floor, whose TOP is at y == 100, wide enough for the bullet to fly past both ends of the action.
        { -2000, 0, -2000, 100, 2000, 100, 2000, 0 }
    };
    TestHelper::AddHullsToWsReq(initializerMapData, hopperMissileHulls, std::vector<bool>(hopperMissileHulls.size(), true), std::vector<bool>(hopperMissileHulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

bool runHopperMissileScenario(FrontendBattle* reusedBattle, const HopperMissileScenario scenario, const char* label, const int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    const uint32_t hopperMissileSkillId = findHopperMissileDemoSkillId();
    auto* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initHopperMissileTestData(initializerMapData, scenario, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    const uint64_t npcUd = APP_CalcNpcUserData(1);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int loopRdfCnt = outerTimerRdfId + 260;
    int newChaserRdfId = 0;

    int npcHpAtStart = -1;
    int acquireRdfId = -1, hitRdfId = -1;
    uint64_t lastSeenTargetUd = 0;
    float minVelY = 0, maxPosVelY = 0;
    // [REMINDER] "stepHopperMissileHoming" ROTATES the velocity, it must never SCALE it -- sampling "|vel|^2" while the bullet is Active proves that.
    float minSpeedSquared = -1.0f, maxSpeedSquared = 0.0f;
    bool bulletEverSeen = false;

    while (loopRdfCnt > outerTimerRdfId) {
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, 0, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "HopperMissileScenario(" << label << ")/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);

        if (0 < outerTimerRdf->npc_count()) {
            const auto& npcChd = outerTimerRdf->npcs(0).chd();
            if (0 > npcHpAtStart) npcHpAtStart = npcChd.hp();
            if (npcChd.hp() < npcHpAtStart && 0 > hitRdfId) hitRdfId = outerTimerRdfId;
        }

        int bulletCnt = outerTimerRdf->bullet_count();
        for (int i = 0; i < bulletCnt; i++) {
            const auto& candBl = outerTimerRdf->bullets(i);
            if (globalPrimitiveConsts->terminating_bullet_id() == candBl.id()) break;
            if (hopperMissileSkillId != candBl.skill_id()) continue;
            bulletEverSeen = true;
            lastSeenTargetUd = candBl.target_ud();
            if (0 != candBl.target_ud() && 0 > acquireRdfId) acquireRdfId = outerTimerRdfId;
            if (candBl.vel_y() < minVelY) minVelY = candBl.vel_y();
            if (candBl.vel_y() > maxPosVelY) maxPosVelY = candBl.vel_y();
            if (BulletState::Active == candBl.bl_state()) {
                // [REMINDER] The demo bullet has no "air_linear_damping", hence "|vel|" is expected to stay exactly at its injected value for as long as it's Active.
                const float candSpeedSquared = candBl.vel_x()*candBl.vel_x() + candBl.vel_y()*candBl.vel_y();
                if (0.0f > minSpeedSquared || candSpeedSquared < minSpeedSquared) minSpeedSquared = candSpeedSquared;
                if (candSpeedSquared > maxSpeedSquared) maxSpeedSquared = candSpeedSquared;
            }
        }

        outerTimerRdfId++;
    }
    const float maxAbsVelY = (maxPosVelY > -minVelY ? maxPosVelY : -minVelY);

    bool scenarioOk = true;
    if (!bulletEverSeen) {
        std::cerr << "HopperMissileScenario(" << label << ")/The pre-populated bullet was never observed in any RenderFrame" << std::endl;
        scenarioOk = false;
    }

    switch (scenario) {
    case HMS_VisionAcquire:
        // The NPC was NOT an initial target, hence a non-empty "target_ud" can only come from the bullet's own vision query.
        if (npcUd != lastSeenTargetUd) {
            std::cerr << "HopperMissileScenario(" << label << ")/Expected the bullet to ACQUIRE npcUd=" << npcUd << " through vision, but the last observed targetUd=" << lastSeenTargetUd << std::endl;
            scenarioOk = false;
        }
        if (0 >= acquireRdfId) {
            std::cerr << "HopperMissileScenario(" << label << ")/The bullet never had a non-empty target" << std::endl;
            scenarioOk = false;
        }
        break;
    case HMS_VisionDropOutOfCone:
        /*
        [REMINDER] The very first RenderFrame observed here is the injected start RDF itself, i.e. the pre-step state which legitimately still carries the pre-populated "target_ud"; from the first STEPPED rdf onwards it must be gone.
        */
        if (0 != lastSeenTargetUd || globalPrimitiveConsts->starting_render_frame_id() < acquireRdfId) {
            std::cerr << "HopperMissileScenario(" << label << ")/Expected the out-of-vision target to be DROPPED on the first stepped rdf, but acquireRdfId=" << acquireRdfId << " and the last observed targetUd=" << lastSeenTargetUd << std::endl;
            scenarioOk = false;
        }
        break;
    case HMS_NoVisionTrace:
        if (npcUd != lastSeenTargetUd) {
            std::cerr << "HopperMissileScenario(" << label << ")/Expected the lock-only bullet to KEEP npcUd=" << npcUd << ", but the last observed targetUd=" << lastSeenTargetUd << std::endl;
            scenarioOk = false;
        }
        break;
    }

    const bool shouldHit = (HMS_VisionDropOutOfCone != scenario);
    if (shouldHit) {
        if (0 >= hitRdfId) {
            std::cerr << "HopperMissileScenario(" << label << ")/Expected the homing bullet to damage the NPC, but its hp stayed at " << npcHpAtStart << std::endl;
            scenarioOk = false;
        }
        if (-1.0f < minVelY) {
            std::cerr << "HopperMissileScenario(" << label << ")/Expected the bullet heading to be ROTATED (a downward vel_y), but minVelY=" << minVelY << std::endl;
            scenarioOk = false;
        }
        /*
        [REMINDER] The injected speed is 360 px/rdf-second and the demo bullet has no "air_linear_damping", so "|vel|^2" must stay at 129600 -- this is the guard against a non-unit turn quaternion, which would scale "|vel|" instead of just rotating it.
        */
        const float injectedSpeedSquared = 360.0f*360.0f;
        if (0.0f > minSpeedSquared || injectedSpeedSquared*1.001f < maxSpeedSquared || injectedSpeedSquared*0.999f > minSpeedSquared) {
            std::cerr << "HopperMissileScenario(" << label << ")/Expected the turn to PRESERVE |vel|^2 == " << injectedSpeedSquared << ", but it ranged over [" << minSpeedSquared << ", " << maxSpeedSquared << "]" << std::endl;
            scenarioOk = false;
        }
    } else {
        if (0 < hitRdfId) {
            std::cerr << "HopperMissileScenario(" << label << ")/Expected NO hit, but the NPC was damaged at rdf=" << hitRdfId << std::endl;
            scenarioOk = false;
        }
        if (0.001f < maxAbsVelY) {
            std::cerr << "HopperMissileScenario(" << label << ")/Expected the target-less bullet to fly STRAIGHT, but maxAbsVelY=" << maxAbsVelY << std::endl;
            scenarioOk = false;
        }
    }

    std::cout << "HopperMissileScenario(" << label << ")/acquireRdfId=" << acquireRdfId << ", hitRdfId=" << hitRdfId << ", npcHpAtStart=" << npcHpAtStart << ", lastSeenTargetUd=" << lastSeenTargetUd << ", minVelY=" << minVelY << ", maxAbsVelY=" << maxAbsVelY << ", speedSquaredRange=[" << minSpeedSquared << ", " << maxSpeedSquared << "]" << std::endl;

    theAllocator->Reset();
    reusedBattle->Clear();
    return scenarioOk;
}

bool runTestCase48(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    [TESTCASE] a vision-guided "hopper_missile" ACQUIRES a target it was never locked onto, then CURVES onto it.
    */
    bool ok = runHopperMissileScenario(reusedBattle, HMS_VisionAcquire, "TestCase48", inSingleJoinIndex, theAllocator);
    if (!ok) {
        std::cerr << "Failed TestCase48: hopper_missile vision-based acquisition & steering" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase48: hopper_missile vision-based acquisition & steering" << std::endl << std::endl;
    return true;
}

bool runTestCase49(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    [TESTCASE] a vision-guided "hopper_missile" DROPS a target that escaped its vision, and then flies straight instead of homing.
    */
    bool ok = runHopperMissileScenario(reusedBattle, HMS_VisionDropOutOfCone, "TestCase49", inSingleJoinIndex, theAllocator);
    if (!ok) {
        std::cerr << "Failed TestCase49: hopper_missile drops an out-of-vision target" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase49: hopper_missile drops an out-of-vision target" << std::endl << std::endl;
    return true;
}

bool runTestCase50(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    [TESTCASE] without any "missile_vision_*" configured, a "hopper_missile" KEEPS tracing its emission-time "target_ud" -- even one that would be out of vision -- until its active frames end.
    */
    bool ok = runHopperMissileScenario(reusedBattle, HMS_NoVisionTrace, "TestCase50", inSingleJoinIndex, theAllocator);
    if (!ok) {
        std::cerr << "Failed TestCase50: hopper_missile without vision keeps tracing" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase50: hopper_missile without vision keeps tracing" << std::endl << std::endl;
    return true;
}

void initTestGolemData(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockGolemTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

/*
[GOLEM] Phase-0 harness: the species exists, spawns as an NPC, falls and rests on the terrain.
Once the compound shape + part semantics land, this case is where "cvSupported never flips", the leg tunnel
and the shield-absorb-vs-hurtbox-damage assertions should be added.
*/
bool runTestCase51(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTestGolemData(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    const auto chSpecies = globalPrimitiveConsts->ch_species();
    const auto golemSpecies = chSpecies.golem();
    /*
    [WARNING] Do NOT hash-lookup "globalConfigConsts->character_configs()" from the test executable:
    the maps are built inside "joltc.dll" which statically links its OWN protobuf copy, hence the
    randomized hash seeds differ across the module boundary and ".at()/count()" report "key not found"
    even though iteration sees the key. Copy the map (or use iteration) instead, like the mock builders do.
    */
    auto characterConfigs = globalConfigConsts->character_configs();
    const auto golemCc = characterConfigs[golemSpecies];

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int loopRdfCnt = outerTimerRdfId + 240;
    int newChaserRdfId = 0;
    bool sawGroundSupport = false;
    bool sawIdle = false;

    while (outerTimerRdfId < loopRdfCnt) {
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, 0, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        JPH_ASSERT(nullptr != outerTimerRdf);
        JPH_ASSERT(1 == outerTimerRdf->npc_count());
        auto& golemNpc = outerTimerRdf->npcs(0);
        auto& golemChd = golemNpc.chd();

        JPH_ASSERT(golemSpecies == golemChd.species_id());
        JPH_ASSERT(golemCc.hp() == golemChd.hp());
        JPH_ASSERT(0.0f < golemChd.y()); // must never sink through the floor

        if (0 != golemChd.ground_ud()) sawGroundSupport = true;
        if (CharacterState::Idle1 == golemChd.ch_state()) sawIdle = true;

        /*
        [PHASE-3] "CPK_TERRAIN_ONLY" veto: the player stands INSIDE the Golem's right leg and must NOT be pushed,
        while the leg still supports the Golem (asserted by "sawGroundSupport" above).
        */
        const auto& playerChd = outerTimerRdf->players(0).chd();
        JPH_ASSERT(70.0f < playerChd.x() && playerChd.x() < 80.0f);

        outerTimerRdfId++;
    }

    /*
    [PHASE-1] The pooled collider of a multipart species must be a compound whose sub-shape tags match
    "CharacterPartConfig.part_idx/kind": tag = partIdx | (role << 12), role 1=HURTBOX, 2=SHIELD, 3=TERRAIN_ONLY.
    */
    const Shape* golemShape = reusedBattle->getCachedChShapeBySpecies(golemSpecies);
    JPH_ASSERT(nullptr != golemShape);
    JPH_ASSERT(EShapeType::Compound == golemShape->GetType());
    const CompoundShape* golemCompound = static_cast<const CompoundShape*>(golemShape);
    JPH_ASSERT((uint32_t)golemCc.parts_size() == golemCompound->GetNumSubShapes());
    JPH_ASSERT(0x1000u == golemCompound->GetCompoundUserData(0)); // body, HURTBOX
    JPH_ASSERT(0x1001u == golemCompound->GetCompoundUserData(1)); // head, HURTBOX
    JPH_ASSERT(0x2002u == golemCompound->GetCompoundUserData(2)); // front fist arm, SHIELD (the back shield arm was removed)
    JPH_ASSERT(0x3003u == golemCompound->GetCompoundUserData(3)); // left leg, TERRAIN_ONLY
    JPH_ASSERT(0x3004u == golemCompound->GetCompoundUserData(4)); // right leg, TERRAIN_ONLY

    JPH_ASSERT(sawGroundSupport);
    JPH_ASSERT(sawIdle);
    std::cout << "Passed TestCase51: Golem spawns, falls and rests on terrain\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

/*
[GOLEM-AI] 1 player + 1 Golem, 150 units apart on a wide flat floor; the Golem starts facing the player with
"NHuntThenIdle". It has vision + "GolemNpcReaction" but NO skills, so it may only walk/jump -- this case asserts
that the movement AI closes the distance and that neither side loses hp.
*/
RenderFrame* mockGolemAiTestStartRdfImpl(google::protobuf::Arena* theAllocator, const float inPlayerX, const float inGolemX, const uint64_t inRevengeUd) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(inPlayerX);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_w(1);

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NHuntThenIdle);
    if (0 != inRevengeUd) {
        // Used by the wall sub-case: the vision raycast is blocked by the wall, so the target is fed through the
        // same "to_revenge_ud" path that a hit-from-afar NPC uses.
        npc1->set_to_revenge_ud(inRevengeUd);
        npc1->set_revenge_rdf_countdown(1000000);
    }
    auto npcCh1 = npc1->mutable_chd();
    auto golemSpecies = chSpecies.golem();
    auto golemCc = characterConfigs[golemSpecies];
    npcCh1->set_x(inGolemX);
    npcCh1->set_y(100);
    npcCh1->set_speed(golemCc.speed());
    npcCh1->set_ch_state(CharacterState::Idle1);
    npcCh1->set_frames_to_recover(0);
    // Facing the player (i.e. -x) so that the vision frustum covers it.
    npcCh1->set_q_x(cTurnbackAroundYAxis.GetX());
    npcCh1->set_q_y(cTurnbackAroundYAxis.GetY());
    npcCh1->set_q_z(cTurnbackAroundYAxis.GetZ());
    npcCh1->set_q_w(cTurnbackAroundYAxis.GetW());
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_hp(golemCc.hp());
    npcCh1->set_species_id(golemSpecies);
    npcCh1->set_bullet_team_id(3);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);
    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);
    return startRdf;
}

RenderFrame* mockGolemAiTestStartRdf(google::protobuf::Arena* theAllocator) {
    return mockGolemAiTestStartRdfImpl(theAllocator, -100.0f, +50.0f, 0);
}

// [PHASE-2] The wall sits between the two, so the vision raycast is blocked and the target is fed via "to_revenge_ud".
RenderFrame* mockGolemTurnaroundStartRdf(google::protobuf::Arena* theAllocator) {
    return mockGolemAiTestStartRdfImpl(theAllocator, -150.0f, +250.0f, BaseBattleCollisionFilter::calcPlayerUserData(1));
}

void initTestGolemAiData(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockGolemAiTestStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

void initTestGolemTurnaroundData(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockGolemTurnaroundStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

bool runTestCase52(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTestGolemAiData(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto golemSpecies = chSpecies.golem();
    auto characterConfigs = globalConfigConsts->character_configs();
    const auto golemCc = characterConfigs[golemSpecies];
    auto playerSpecies = chSpecies.bountyhunter();
    const auto playerCc = characterConfigs[playerSpecies];

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int loopRdfCnt = outerTimerRdfId + 300;
    int newChaserRdfId = 0;
    bool sawWalking = false;
    float minGolemX = 1.0e9f;

    while (outerTimerRdfId < loopRdfCnt) {
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, 0, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        // [REMINDER] "FRONTEND_Step" computes frame "outerTimerRdfId + 1"; "outerTimerRdfId" itself has already been consumed (its "cached_cue_cmd" was cleared pre-physics).
        auto steppedRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId + 1);
        JPH_ASSERT(nullptr != steppedRdf);
        JPH_ASSERT(1 == steppedRdf->npc_count());
        auto& golemChd = steppedRdf->npcs(0).chd();
        auto& playerChd = steppedRdf->players(0).chd();

        JPH_ASSERT(0.0f < golemChd.y());
        JPH_ASSERT(0.0f < playerChd.y());
        // Movement-only AI: no damage on either side.
        JPH_ASSERT(golemCc.hp() == golemChd.hp());
        JPH_ASSERT(playerCc.hp() == playerChd.hp());

        if (CharacterState::Walking == golemChd.ch_state()) sawWalking = true;
        if (golemChd.x() < minGolemX) minGolemX = golemChd.x();
        outerTimerRdfId++;
    }

    // The Golem loses the player ~120 px before reaching it (own body is a blind spot) and must then stand still.
    JPH_ASSERT(sawWalking);
    JPH_ASSERT(minGolemX < +40.0f);   // walked from +50 towards the player (at -100) ...
    JPH_ASSERT(-40.0f < minGolemX);   // ... and stopped about one body radius short of it
    JPH_ASSERT(-160.0f < minGolemX);  // and stayed inside the arena

    /*
    [PHASE-2] Wall turnaround: same two characters, but a wall between them. The wall blocks the vision raycast,
    hence the target is provided through "to_revenge_ud"; the Golem must walk left, be stopped by the wall, and
    walk away again instead of pressing into it forever (see "GolemNpcReaction::postStepDeriveNpcVisionReaction").
    */
    theAllocator->Reset();
    reusedBattle->Clear();

    std::vector<std::vector<float>> walledHulls(hulls);
    walledHulls.push_back({-20.0f, 100.0f, 40.0f, 100.0f, 40.0f, 400.0f, -20.0f, 400.0f}); // right face at x=40

    WsReq* walledMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTestGolemTurnaroundData(walledMapData, walledHulls, theAllocator);
    reusedBattle->ResetStartRdf(walledMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    float minWalledGolemX = 1.0e9f;
    float peakAfterMinX = -1.0e9f;
    bool sawTurnback = false;
    outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int walledLoopRdfCnt = outerTimerRdfId + 300;
    newChaserRdfId = 0;
    while (outerTimerRdfId < walledLoopRdfCnt) {
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, 0, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        auto steppedRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId + 1);
        JPH_ASSERT(nullptr != steppedRdf);
        JPH_ASSERT(1 == steppedRdf->npc_count());
        const float golemX = steppedRdf->npcs(0).chd().x();
        if (golemX < minWalledGolemX) {
            minWalledGolemX = golemX;
            peakAfterMinX = golemX;
        }
        if (peakAfterMinX < golemX) {
            peakAfterMinX = golemX;
            if (20.0f < peakAfterMinX - minWalledGolemX) sawTurnback = true;
        }
        outerTimerRdfId++;
    }

    JPH_ASSERT(minWalledGolemX < 200.0f); // approached the wall from +250
    JPH_ASSERT(40.0f < minWalledGolemX);  // never crossed the wall (right face at x=40)
    JPH_ASSERT(sawTurnback);              // walked away from the wall instead of pressing into it

    std::cout << "Passed TestCase52: Golem movement AI (chase + wall turnaround, minGolemX=" << minGolemX << ", minWalledX=" << minWalledGolemX << ")\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

/*
[GOLEM-CROTCH] Player spawned inside the Golem's footprint: it must never be acquired, so no walking and no turns.
*/
RenderFrame* mockGolemCrotchStartRdf(google::protobuf::Arena* theAllocator) {
    return mockGolemAiTestStartRdfImpl(theAllocator, +50.0f, +50.0f, 0);
}

void initTestGolemCrotchData(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockGolemCrotchStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

bool runTestCase53(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTestGolemCrotchData(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto golemSpecies = chSpecies.golem();
    auto characterConfigs = globalConfigConsts->character_configs();
    const auto golemCc = characterConfigs[golemSpecies];

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int loopRdfCnt = outerTimerRdfId + 180;
    int newChaserRdfId = 0;
    bool sawWalking = false;
    bool sawHunting = false;
    float maxAbsGolemXOffset = 0;
    int facingFlips = 0;
    int prevFacingSign = 0;
    NpcGoal finalGoal = NpcGoal::NIdle;
    float finalAbsDxToPlayer = 0;

    while (outerTimerRdfId < loopRdfCnt) {
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, 0, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        // [REMINDER] "FRONTEND_Step" computes frame "outerTimerRdfId + 1"; see "runTestCase52".
        auto steppedRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId + 1);
        JPH_ASSERT(nullptr != steppedRdf);
        JPH_ASSERT(1 == steppedRdf->npc_count());
        auto& golemNpc = steppedRdf->npcs(0);
        auto& golemChd = golemNpc.chd();
        auto& playerChd = steppedRdf->players(0).chd();

        JPH_ASSERT(0.0f < golemChd.y());
        JPH_ASSERT(golemCc.hp() == golemChd.hp());
        if (CharacterState::Walking == golemChd.ch_state()) sawWalking = true;
        if (0 != golemChd.locking_on_ud()) sawHunting = true;

        const float absOffset = std::abs(golemChd.x() - +50.0f);
        if (maxAbsGolemXOffset < absOffset) maxAbsGolemXOffset = absOffset;

        Quat golemQ;
        Vec3 golemFacing;
        BaseBattleCollisionFilter::calcChdFacing(golemChd, golemQ, golemFacing);
        const int facingSign = (0 < golemFacing.GetX() ? 1 : -1);
        if (0 != prevFacingSign && prevFacingSign != facingSign) facingFlips++;
        prevFacingSign = facingSign;

        finalGoal = golemNpc.goal_as_npc();
        finalAbsDxToPlayer = std::abs(golemChd.x() - playerChd.x());
        outerTimerRdfId++;
    }

    JPH_ASSERT(!sawHunting);              // the opponent inside the footprint must never be acquired at all
    JPH_ASSERT(!sawWalking);              // hence never any move command towards it ...
    JPH_ASSERT(0 == facingFlips);         // ... and never a 180-degree turn towards it
    JPH_ASSERT(maxAbsGolemXOffset < 5.0f); // it stays where it spawned instead of walking over/away from the player
    JPH_ASSERT(NpcGoal::NIdle == finalGoal);
    JPH_ASSERT(finalAbsDxToPlayer < golemCc.capsule_radius()); // the player is still standing in the crotch

    std::cout << "Passed TestCase53: Golem treats its own crotch space as a blind spot (maxAbsGolemXOffset=" << maxAbsGolemXOffset << ", facingFlips=" << facingFlips << ", finalGoal=" << (int)finalGoal << ")\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

bool runTestCase54(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest54Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    const PickableConfig* bombPickableConfigPtr = nullptr;
    for (const auto& pair : globalConfigConsts->pickable_configs()) {
        if (pair.first != globalPrimitiveConsts->pkts().bomb()) continue;
        bombPickableConfigPtr = &pair.second;
        break;
    }
    if (nullptr == bombPickableConfigPtr) {
        std::ostringstream keyOss;
        keyOss << "TestCase54/CANNOT RUN: no pickable_config for pickup_type=" << globalPrimitiveConsts->pkts().bomb()
               << ", pickable_configs.size()=" << globalConfigConsts->pickable_configs().size() << ", keys=[";
        for (const auto& pair : globalConfigConsts->pickable_configs()) keyOss << pair.first << " ";
        keyOss << "]";
        std::cerr << keyOss.str() << std::endl;
        exit(1);
    }
    const auto& bombPickableConfig = *bombPickableConfigPtr;
    JPH_ASSERT(bombPickableConfig.has_grants_adhoc_skill_id());
    const uint32_t bombSkillId = bombPickableConfig.grants_adhoc_skill_id();
    JPH_ASSERT(globalPrimitiveConsts->no_skill() != bombSkillId);

    const uint64_t cBtnDOnly = 128; // "encodeInput(0, 0, 0,0,0, 1, 0,0,0,0)": BtnD level only
    const int startRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int maxRdfId = startRdfId + 10 * globalPrimitiveConsts->battle_dynamics_fps();

    int pickedRdfId = -1, castRdfId = -1, castRequestRdfId = -1, emptyPressRdfId = -1;
    bool castRequested = false;
    bool sawProjectile = false, sawExplosion = false, emptyPressIsNoOp = false;
    int newChaserRdfId = 0;

    int outerTimerRdfId = startRdfId;
    while (outerTimerRdfId < maxRdfId) {
        uint64_t inSingleInput = 0;
        if (0 < pickedRdfId && !castRequested) {
            // Press BtnD exactly once after the pickup.
            inSingleInput = cBtnDOnly;
            castRequested = true;
            castRequestRdfId = outerTimerRdfId;
        } else if (0 < castRdfId && 0 > emptyPressRdfId && outerTimerRdfId >= castRdfId + 2 * globalPrimitiveConsts->battle_dynamics_fps()) {
            // Long after the skill ended: an EMPTY slot must swallow the press.
            inSingleInput = cBtnDOnly;
            emptyPressRdfId = outerTimerRdfId;
        }

        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        const CharacterDownsync& chd = outerTimerRdf->players(0).chd();

        if (0 > pickedRdfId && 0 < chd.inventory_slots_size()) {
            const InventorySlot& slot0 = chd.inventory_slots(0);
            if (bombSkillId == slot0.adhoc_skill_id()) {
                JPH_ASSERT(InventorySlotStockType::QuotaIv == slot0.stock_type());
                JPH_ASSERT(1 == slot0.quota());
                // The slot carries no badge name any more: an adhoc slot's icon is the owner's own slot config.
                pickedRdfId = outerTimerRdfId;
                std::cout << "TestCase54/picked up at rdfId=" << pickedRdfId << ", slot0.quota=" << slot0.quota() << std::endl;
            }
        }

        if (0 < pickedRdfId && 0 > castRdfId && bombSkillId == chd.active_skill_id()) {
            JPH_ASSERT(CharacterState::AdhocBomb == chd.ch_state());
            JPH_ASSERT(0 == chd.inventory_slots(0).quota());
            JPH_ASSERT(globalPrimitiveConsts->no_skill() == chd.inventory_slots(0).adhoc_skill_id());
            castRdfId = outerTimerRdfId;
            std::cout << "TestCase54/cast at rdfId=" << castRdfId << " (requested @" << castRequestRdfId << "), chState=" << (int)chd.ch_state() << std::endl;
        }

        if (0 < emptyPressRdfId && outerTimerRdfId == emptyPressRdfId + 1) {
            JPH_ASSERT(CharacterState::AdhocBomb != chd.ch_state());
            emptyPressIsNoOp = true;
        }

        for (int b = 0; b < outerTimerRdf->bullet_count(); b++) {
            const Bullet& bl = outerTimerRdf->bullets(b);
            if (bombSkillId != bl.skill_id()) continue;
            if (1 == bl.active_skill_hit()) sawProjectile = true;
            if (2 == bl.active_skill_hit()) sawExplosion = true;
        }

        outerTimerRdfId++;
        if (sawExplosion && emptyPressIsNoOp) break;
    }

    JPH_ASSERT(0 < pickedRdfId);
    JPH_ASSERT(0 < castRdfId);
    JPH_ASSERT(sawProjectile);
    JPH_ASSERT(sawExplosion);
    JPH_ASSERT(emptyPressIsNoOp);

    std::cout << "Passed TestCase54: pickable adhoc Bomb (grant -> BtnD use -> explosion, empty slot no-op)\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

/*
[GOLEM-CORNER] A patrolling Golem walking into a wall must turn around once instead of vibrating in place.
*/
RenderFrame* mockGolemCornerStartRdf(google::protobuf::Arena* theAllocator) {
    // Player behind the Golem (it faces +x), i.e. in its blind spot.
    auto* startRdf = mockGolemAiTestStartRdfImpl(theAllocator, +90.0f, +300.0f, 0);
    auto* npc1 = startRdf->mutable_npcs(0);
    npc1->set_goal_as_npc(NpcGoal::NPatrol);
    auto* npcCh1 = npc1->mutable_chd();
    // Face +x so the patrol cue walks it into the right wall.
    npcCh1->set_q_x(0);
    npcCh1->set_q_y(0);
    npcCh1->set_q_z(0);
    npcCh1->set_q_w(1);
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    // Same constant cue that "transitToPatrol" writes for a +x facing.
    InputFrameDecoded patrolIfd;
    BaseBattleCollisionFilter::decodeInput(npc1->cached_cue_cmd(), &patrolIfd);
    patrolIfd.set_dx(+2);
    patrolIfd.set_dy(0);
    npc1->set_cached_cue_cmd(BaseBattleCollisionFilter::encodeInput(patrolIfd));
    return startRdf;
}

void initTestGolemCornerData(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockGolemCornerStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

bool runTestCase55(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTestGolemCornerData(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto golemSpecies = chSpecies.golem();
    auto characterConfigs = globalConfigConsts->character_configs();
    const auto golemCc = characterConfigs[golemSpecies];

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int loopRdfCnt = outerTimerRdfId + 240;
    int newChaserRdfId = 0;
    float maxGolemX = -1.0e9f;
    float deepestAfterMaxX = 1.0e9f;
    bool sawTurnback = false;
    int dxFlips = 0;
    int prevDxSign = 0;
    bool sawWalking = false;

    while (outerTimerRdfId < loopRdfCnt) {
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, 0, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        auto steppedRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId + 1);
        JPH_ASSERT(nullptr != steppedRdf);
        JPH_ASSERT(1 == steppedRdf->npc_count());
        auto& golemNpc = steppedRdf->npcs(0);
        auto& golemChd = golemNpc.chd();
        JPH_ASSERT(0.0f < golemChd.y());
        JPH_ASSERT(golemCc.hp() == golemChd.hp());

        if (CharacterState::Walking == golemChd.ch_state()) sawWalking = true;

        InputFrameDecoded cmdIfd;
        BaseBattleCollisionFilter::decodeInput(golemNpc.cached_cue_cmd(), &cmdIfd);
        const int dxSign = (0 == cmdIfd.dx() ? 0 : (0 < cmdIfd.dx() ? 1 : -1));
        if (0 != dxSign && 0 != prevDxSign && dxSign != prevDxSign) dxFlips++;
        if (0 != dxSign) prevDxSign = dxSign;

        // The wall is on the +x side: it walks INTO it (+x), then must walk back (-x).
        if (maxGolemX < golemChd.x()) {
            maxGolemX = golemChd.x();
            deepestAfterMaxX = golemChd.x();
        }
        if (golemChd.x() < deepestAfterMaxX) {
            deepestAfterMaxX = golemChd.x();
            if (20.0f < maxGolemX - deepestAfterMaxX) sawTurnback = true;
        }
        outerTimerRdfId++;
    }

    // Regression guard: the jitter inverted the patrol cue on every rdf of the grace window (~240 flips).
    JPH_ASSERT(sawWalking);
    JPH_ASSERT(10 >= dxFlips);
    JPH_ASSERT(350.0f < maxGolemX);   // walked into the right wall (spawned at +300)
    JPH_ASSERT(sawTurnback);          // and then walked back at least 20 px instead of vibrating in place

    std::cout << "Passed TestCase55: Golem patrol wall turn-around (maxGolemX=" << maxGolemX << ", dxFlips=" << dxFlips << ")\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

std::map<int, uint64_t> testCmds56 = {
    {0, 0},
    {116, 0},
    {117, 256},
    {121, 3},
    {200, 3},
    {201, 0},
    {2048, 0},
};

bool runTestCase56(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest28Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int loopRdfCnt = outerTimerRdfId + 800;
    int newChaserRdfId = 0;

    int dodgeRdfId = -1;
    int slideStartRdfId = -1, slideEndRdfId = -1;
    int hpAtSlideStart = -1, hpAtSlideEnd = -1, hpAtEnd = -1;
    int32_t maxFospDuringSlide = 0;
    int32_t maxFriDuringSlide = 0;
    int armedRdfsNotSliding = 0;

    while (loopRdfCnt > outerTimerRdfId) {
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds56, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase56/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }

        FRONTEND_Step(reusedBattle);

        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        const CharacterDownsync& p1Chd = outerTimerRdf->players(0).chd();

        const bool isSliding = (Sliding == p1Chd.ch_state());
        if (isSliding && 0 > slideStartRdfId) {
            slideStartRdfId = outerTimerRdfId;
            hpAtSlideStart = p1Chd.hp();
        }
        if (isSliding) {
            slideEndRdfId = outerTimerRdfId;
            hpAtSlideEnd = p1Chd.hp();
            maxFospDuringSlide = std::max<int32_t>(maxFospDuringSlide, p1Chd.frames_to_omit_soft_pushback());
            maxFriDuringSlide = std::max<int32_t>(maxFriDuringSlide, p1Chd.frames_invincible());
        }
        if (isSliding && 0 > dodgeRdfId && 20 <= p1Chd.frames_invincible()) {
            dodgeRdfId = outerTimerRdfId;
        }
        if (0 > dodgeRdfId && 0 < p1Chd.frames_to_omit_soft_pushback()) {
            // defensive: the timer can never precede the grant
            dodgeRdfId = outerTimerRdfId;
        }
        if (0 <= dodgeRdfId && 0 < p1Chd.frames_to_omit_soft_pushback() && !isSliding) {
            armedRdfsNotSliding++;
        }

        if (112 <= outerTimerRdfId && outerTimerRdfId < 158) {
            std::cout << "TestCase56/rdfId=" << outerTimerRdfId
                      << ", hp=" << p1Chd.hp()
                      << ", cs=" << p1Chd.ch_state()
                      << ", fc=" << p1Chd.frames_in_ch_state()
                      << ", rec=" << p1Chd.frames_to_recover()
                      << ", fri=" << p1Chd.frames_invincible()
                      << ", fosp=" << p1Chd.frames_to_omit_soft_pushback()
                      << ", vel=(" << p1Chd.vel_x() << ", " << p1Chd.vel_y() << ")"
                      << ", x=" << p1Chd.x()
                      << ", bulletCount=" << outerTimerRdf->bullet_count()
                      << std::endl;
        }

        hpAtEnd = p1Chd.hp();
        outerTimerRdfId++;
    }

    std::cout << "TestCase56/dodgeRdfId=" << dodgeRdfId << ", slide=[" << slideStartRdfId << ", " << slideEndRdfId << "], hp=[" << hpAtSlideStart << ", " << hpAtSlideEnd << "], hpAtEnd=" << hpAtEnd << ", maxFospDuringSlide=" << maxFospDuringSlide << ", maxFriDuringSlide=" << maxFriDuringSlide << ", armedRdfsNotSliding=" << armedRdfsNotSliding << std::endl;
    JPH_ASSERT(0 <= slideStartRdfId && slideStartRdfId < slideEndRdfId);
    JPH_ASSERT(slideStartRdfId <= dodgeRdfId && dodgeRdfId <= slideEndRdfId);
    // A dodge arms both counters to the SAME value (see "grantDodgeFrames"), which is what keeps the body non-solid for exactly as long as
    // it is invincible; the pair also catches a dodge length inflated by the remaining recovery instead of the config value.
    JPH_ASSERT(0 < maxFospDuringSlide && maxFospDuringSlide == maxFriDuringSlide);
    JPH_ASSERT(hpAtSlideStart == hpAtSlideEnd);
    JPH_ASSERT(hpAtEnd <= hpAtSlideStart);
    JPH_ASSERT(0 == armedRdfsNotSliding);

    std::cout << "Passed TestCase56: auto ground dodge on an incoming Active bullet (dodgeRdfId=" << dodgeRdfId << ", slid=[" << slideStartRdfId << ", " << slideEndRdfId << "], dodgeRdfCnt=" << maxFospDuringSlide << ")\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

/*
[F2] The third borrow site: "WriteSingleStepFrameLog" adopts a "RenderFrame" out of "rdfBuffer" into a "FrameLog"
living on "pbTempAllocator" ("unsafe_arena_set_allocated_rdf"), and "ArenaFreeFrameLog" must detach it WITHOUT
deleting -- deleting would be a double free against the rdf ring buffer's arena. Same contract as "BackendTest/TestCase7".
*/
bool runTestCase0(char* pbBytesPtr, int pbBytesCnt) {
    /*
    [LEAK] "PrimitiveConsts_Init" runs once per level load (see "AbstractJoltMapController.Start"), i.e. it MUST
    release the "BaseNpcReaction" instances already held by "globalNpcReactionMap" instead of overwriting those map
    entries and orphaning the previous instances.
    */
    const int reactionCntBefore = gNpcReactionLiveCnt.load();
    const std::size_t reactionMapCntBefore = globalNpcReactionMap.size();
    PrimitiveConsts_Init(pbBytesPtr, pbBytesCnt);
    const int reactionCntAfter = gNpcReactionLiveCnt.load();
    const std::size_t reactionMapCntAfter = globalNpcReactionMap.size();
    std::cout << "[TestCase0] reaction-map re-init: entries=" << reactionMapCntBefore << "->" << reactionMapCntAfter
              << ", liveInstances=" << reactionCntBefore << "->" << reactionCntAfter << std::endl;
    const bool noLeak = (0 < reactionCntBefore && reactionCntBefore == reactionCntAfter && reactionMapCntBefore == reactionMapCntAfter);
    std::cout << (noLeak ? "Passed TestCase0: reaction-map re-init is leak-free (entries=" : "FAILED TestCase0: reaction-map re-init leaks instances (entries=")
              << reactionMapCntAfter << ", liveInstances=" << reactionCntAfter << ")\n" << std::endl;
    JPH_ASSERT(noLeak);
    return noLeak;
}

bool runLeakDetection() {
    /*
    [LEAK] Counterpart of TestCase0: "JPH_Shutdown" must release the reaction table as well, instead of leaving it
    to process exit -- after the DLL's globals are torn down no instance may remain alive.
    */
    const int reactionCntAfterShutdown = gNpcReactionLiveCnt.load();
    const bool noResidue = (0 == reactionCntAfterShutdown && nullptr == globalPrimitiveConsts && nullptr == globalConfigConsts);
    std::cout << "[LeakDetection] shutdown: liveInstances=" << reactionCntAfterShutdown
              << ", globalPrimitiveConsts=" << (nullptr == globalPrimitiveConsts ? "null" : "SET")
              << ", globalConfigConsts=" << (nullptr == globalConfigConsts ? "null" : "SET") << std::endl;
    std::cout << (noResidue ? "Passed LeakDetection: JPH_Shutdown releases the reaction table and the config tables (liveInstances=" : "FAILED LeakDetection: JPH_Shutdown leaves DLL globals alive (liveInstances=")
              << reactionCntAfterShutdown << ")\n" << std::endl;
    JPH_ASSERT(noResidue);
    return noResidue;
}

bool runTestCase57(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest1Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    bool ok = true;
    auto check = [&ok](const bool cond, const char* what) {
        if (!cond) {
            std::cout << "  FAILED: " << what << std::endl;
            ok = false;
        }
    };

    const int slotId = reusedBattle->frameLogBuffer.EdFrameId; // "DryPut()" will assign this id
    RenderFrame* borrowedRdf = reusedBattle->rdfBuffer.GetLast();
    check(nullptr != borrowedRdf, "rdfBuffer holds an rdf to borrow");
    const int borrowedRdfId = (nullptr == borrowedRdf ? 0 : borrowedRdf->id());

    InputFrameDownsync delayedIfd;
    delayedIfd.set_confirmed_list(0);
    delayedIfd.set_udp_confirmed_list(0);
    delayedIfd.set_input_count(1);
    delayedIfd.add_input_list(0);

    reusedBattle->WriteSingleStepFrameLog(slotId - 1, borrowedRdf, 0, 0, slotId - 1, &delayedIfd, false);
    FrameLog* frameLog = reusedBattle->frameLogBuffer.GetByFrameId(slotId);
    check(nullptr != frameLog, "frame log allocated for the slot");
    check(nullptr != frameLog && frameLog->has_rdf() && &frameLog->rdf() == borrowedRdf, "frame log borrowed the rdf, not copied");

    // The exact helper the production code calls on slot reuse and for every slot in "Clear()".
    BaseBattle::ArenaFreeFrameLog(frameLog, &reusedBattle->pbTempAllocator);
    check(!frameLog->has_rdf(), "ArenaFreeFrameLog detached the borrowed rdf");
    check(borrowedRdfId == borrowedRdf->id(), "borrowed rdf survived the detach (no delete)");
    check(borrowedRdf == reusedBattle->rdfBuffer.GetByFrameId(borrowedRdfId), "rdfBuffer still holds that rdf");

    // The slot must be immediately reusable, i.e. the detach left it clean.
    reusedBattle->WriteSingleStepFrameLog(slotId - 1, borrowedRdf, 0, 0, slotId - 1, &delayedIfd, false);
    check(frameLog->has_rdf() && &frameLog->rdf() == borrowedRdf, "slot reusable after the detach");

    // A snatch can skip frame ids: the log must still land in the slot of its own rdfId, with
    // the skipped ids padded instead of shifting the following logs into the wrong slots.
    const int skippedToSlot = slotId + 3;
    reusedBattle->WriteSingleStepFrameLog(skippedToSlot - 1, borrowedRdf, 0, 0, skippedToSlot - 1, &delayedIfd, false);
    for (int fid = slotId + 1; fid < skippedToSlot; ++fid) {
        FrameLog* skippedSlot = reusedBattle->frameLogBuffer.GetByFrameId(fid);
        check(nullptr == skippedSlot || !skippedSlot->has_rdf(), "skipped frame id has no borrowed rdf");
    }
    FrameLog* afterGapLog = reusedBattle->frameLogBuffer.GetByFrameId(skippedToSlot);
    check(nullptr != afterGapLog && afterGapLog->has_rdf() && &afterGapLog->rdf() == borrowedRdf, "frame log lands in its own rdfId slot after skipped ids");
    check(skippedToSlot + 1 == reusedBattle->frameLogBuffer.EdFrameId, "frame log buffer end tracks the written rdfId");

    std::cout << (ok ? "Passed TestCase57: frame-log borrow/release keeps the rdf alive" : "FAILED TestCase57: frame-log borrow/release contract violated") << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return ok;
}

static void probeOmitSoftPushbackPassThrough(std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* arena, bool armDodgeCounters, int* outCrossRdfId, float* outMinGap) {
    *outCrossRdfId = -1;
    *outMinGap = 1.0e9f;

    FrontendBattle* battle = static_cast<FrontendBattle*>(FRONTEND_CreateBattle(512, true));
    WsReq* req = google::protobuf::Arena::Create<WsReq>(arena);
    RenderFrame* startRdf = mockBlackShooterTestStartRdf(arena);
    startRdf->mutable_npcs(0)->set_goal_as_npc(NpcGoal::NIdle);
    startRdf->mutable_npcs(0)->mutable_chd()->set_x(400);
    startRdf->mutable_npcs(0)->mutable_chd()->set_y(100);
    if (armDodgeCounters) {
        // The same pair "grantDodgeFrames" arms; "frames_invincible" too, otherwise the NPC's shells add knockback noise.
        startRdf->mutable_players(0)->mutable_chd()->set_frames_to_omit_soft_pushback(400);
        startRdf->mutable_players(0)->mutable_chd()->set_frames_invincible(400);
    }
    TestHelper::AddHullsToWsReq(req, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    req->set_allocated_self_parsed_rdf(startRdf);
    battle->ResetStartRdf(req, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    const int startingRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int newChaserRdfId = 0;
    for (int rdfId = startingRdfId; rdfId < startingRdfId + 120; rdfId++) {
        uint64_t inSingleInput = (startingRdfId + 20 <= rdfId) ? 3u : 0u; // hold "right"
        FRONTEND_UpsertSelfCmd(battle, inSingleInput, &newChaserRdfId);
        FRONTEND_Step(battle);

        auto rdf = battle->rdfBuffer.GetByFrameId(rdfId);
        const CharacterDownsync& p1Chd = rdf->players(0).chd();
        const CharacterDownsync& npcChd = rdf->npcs(0).chd();
        float gap = npcChd.x() - p1Chd.x();
        if (gap < *outMinGap && p1Chd.x() > 340.f) *outMinGap = gap;
        if (0 > *outCrossRdfId && p1Chd.x() > npcChd.x() + 20.f) *outCrossRdfId = rdfId;

        if (rdfId < startingRdfId + 20 || 0 == ((rdfId - startingRdfId) % 10)) {
            std::cout << "  [PROBE_OSP arm=" << (armDodgeCounters ? 1 : 0) << "] rdf=" << rdfId
                      << " p1x=" << p1Chd.x() << " p1y=" << p1Chd.y() << " cs=" << p1Chd.ch_state()
                      << " fri=" << p1Chd.frames_invincible() << " fosp=" << p1Chd.frames_to_omit_soft_pushback()
                      << " hp=" << p1Chd.hp()
                      << " npcx=" << npcChd.x() << " npcCs=" << npcChd.ch_state()
                      << " gap=" << gap << std::endl;
        }
    }

    arena->Reset();
    battle->Clear();
    APP_DestroyBattle(battle);
}

bool runTestCase58(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    int crossPlain = -1, crossArmed = -1;
    float gapPlain = 0.f, gapArmed = 0.f;

    probeOmitSoftPushbackPassThrough(hulls, inSingleJoinIndex, theAllocator, false, &crossPlain, &gapPlain);
    probeOmitSoftPushbackPassThrough(hulls, inSingleJoinIndex, theAllocator, true, &crossArmed, &gapArmed);

    std::cout << "TestCase58/withoutCounters crossRdf=" << crossPlain << ", minGap=" << gapPlain
              << "; withCounters crossRdf=" << crossArmed << ", minGap=" << gapArmed << std::endl;
    // Without the counters the NPC's body stops the player short of its centre; with them the player walks through, i.e. a negative gap.
    JPH_ASSERT(0 > crossPlain);
    JPH_ASSERT(0.f < gapPlain && 40.f > gapPlain);
    JPH_ASSERT(0 <= crossArmed);
    JPH_ASSERT(0.f > gapArmed);

    std::cout << "Passed TestCase58: omit-soft-pushback lets the slide pass through a stationary body (crossRdf=" << crossArmed << ", minGap=" << gapArmed << ")\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

// Program entry point
/*
[GOLEM-ALLY-VISION] Occlusion by characters is TEAM-scoped: a same-team Golem standing next to a BlackSaber1 must not
blind it (a teammate is physically inert, so it must not be optically opaque either), while an OTHER-TEAM character
standing in between must still hide the target, and a real wall must still block acquisition as before. Also pins the
other half of "allies are inert": a same-team contact is a sensor, so a Golem spawned exactly on top of the
BlackSaber1 displaces neither of them.

Geometry: the BlackSaber1 ("BS1") stands at x=+50 facing -x, its vision frustum is 32..48 wide and its eye is
only "VisionOffsetX"=16 px in front of its centre, i.e. at x=+34, y=+10 above the feet. The player sits at x=+5,
45 px ahead and inside that frustum. The Golem's parts reach the eye line only through its "CPK_TERRAIN_ONLY"
legs (boxes 66x72 at JointOffsetX=+-47), which is exactly why the ally used to hide the player.
*/
typedef struct AllyGolemVisionRun {
    bool sawLockedOn = false;
    bool sawWalking = false;
    float minBsX = 1.0e9f;
    float maxAbsBsXOffsetFromSpawn = 0;
    float maxAbsGolemXOffsetFromSpawn = 0;
    bool teamRuleProbed = false;
    bool probedAllyIsTeammate = false;
    bool probedOppoIsTeammate = false;
    bool probedPlayerIsTeammate = false;
} AllyGolemVisionRun;

RenderFrame* mockAllyGolemVisionStartRdf(google::protobuf::Arena* theAllocator, const float inPlayerX, const float inBsX, const float inGolemX, const NpcGoal inBsGoal, const bool inWithGolem, const float inBlockerX, const bool inWithBlocker) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto* startRdf = TestHelper::NewPreallocatedRdf(1, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    auto characterConfigs = globalConfigConsts->character_configs();

    auto* player1 = startRdf->mutable_players(0);
    auto* playerCh1 = player1->mutable_chd();
    const auto playerSpecies = chSpecies.bountyhunter();
    const auto playerCc = characterConfigs[playerSpecies];
    playerCh1->set_x(inPlayerX);
    playerCh1->set_y(100);
    playerCh1->set_speed(playerCc.speed());
    playerCh1->set_ch_state(CharacterState::Idle1);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_hp(playerCc.hp());
    playerCh1->set_species_id(playerSpecies);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_w(1);

    uint32_t npcIdCounter = 1;
    if (inWithGolem) {
        // [REMINDER] "NIdle" keeps the Golem parked (its own footprint is a blind spot, so it never acquires the
        // player 45 px away); the case is about the ally body, not about the Golem's movement AI.
        auto* golemNpc = startRdf->mutable_npcs(0);
        golemNpc->set_id(npcIdCounter++);
        golemNpc->set_goal_as_npc(NpcGoal::NIdle);
        const auto golemSpecies = chSpecies.golem();
        const auto golemCc = characterConfigs[golemSpecies];
        auto* golemChd = golemNpc->mutable_chd();
        golemChd->set_x(inGolemX);
        golemChd->set_y(100);
        golemChd->set_speed(golemCc.speed());
        golemChd->set_ch_state(CharacterState::Idle1);
        golemChd->set_frames_to_recover(0);
        golemChd->set_q_x(cTurnbackAroundYAxis.GetX());
        golemChd->set_q_y(cTurnbackAroundYAxis.GetY());
        golemChd->set_q_z(cTurnbackAroundYAxis.GetZ());
        golemChd->set_q_w(cTurnbackAroundYAxis.GetW());
        golemChd->set_aiming_q_x(0);
        golemChd->set_aiming_q_y(0);
        golemChd->set_aiming_q_z(0);
        golemChd->set_aiming_q_w(1);
        golemChd->set_hp(golemCc.hp());
        golemChd->set_species_id(golemSpecies);
        golemChd->set_bullet_team_id(3); // same team as the BlackSaber1
    }

    const int bsIdx = (inWithGolem ? 1 : 0);
    auto* bsNpc = startRdf->mutable_npcs(bsIdx);
    bsNpc->set_id(npcIdCounter++);
    bsNpc->set_goal_as_npc(inBsGoal);
    const auto bsSpecies = chSpecies.blacksaber1();
    const auto bsCc = characterConfigs[bsSpecies];
    auto* bsChd = bsNpc->mutable_chd();
    bsChd->set_x(inBsX);
    bsChd->set_y(100);
    bsChd->set_speed(bsCc.speed());
    bsChd->set_ch_state(CharacterState::Idle1);
    bsChd->set_frames_to_recover(0);
    // Facing -x, i.e. toward the player, so the vision frustum covers it.
    bsChd->set_q_x(cTurnbackAroundYAxis.GetX());
    bsChd->set_q_y(cTurnbackAroundYAxis.GetY());
    bsChd->set_q_z(cTurnbackAroundYAxis.GetZ());
    bsChd->set_q_w(cTurnbackAroundYAxis.GetW());
    bsChd->set_aiming_q_x(0);
    bsChd->set_aiming_q_y(0);
    bsChd->set_aiming_q_z(0);
    bsChd->set_aiming_q_w(1);
    bsChd->set_hp(bsCc.hp());
    bsChd->set_species_id(bsSpecies);
    bsChd->set_bullet_team_id(3);

    if (inWithBlocker) {
        // [REMINDER] A humanoid of the PLAYER's team, i.e. an OTHER-TEAM character for the BlackSaber1: it must still
        // hide the player standing behind it. A 16x32 humanoid at x=+22 spans x 14..30, so the BlackSaber1's eye at
        // x=+34 starts outside it while the ray towards the player (whose near face is at x=+13) crosses it.
        const int blockerIdx = (inWithGolem ? 2 : 1);
        auto* blockerNpc = startRdf->mutable_npcs(blockerIdx);
        blockerNpc->set_id(npcIdCounter++);
        blockerNpc->set_goal_as_npc(NpcGoal::NIdle);
        const auto blockerSpecies = chSpecies.policeman1();
        const auto blockerCc = characterConfigs[blockerSpecies];
        auto* blockerChd = blockerNpc->mutable_chd();
        blockerChd->set_x(inBlockerX);
        blockerChd->set_y(100);
        blockerChd->set_speed(blockerCc.speed());
        blockerChd->set_ch_state(CharacterState::Idle1);
        blockerChd->set_frames_to_recover(0);
        blockerChd->set_q_w(1);
        blockerChd->set_aiming_q_w(1);
        blockerChd->set_hp(blockerCc.hp());
        blockerChd->set_species_id(blockerSpecies);
        blockerChd->set_bullet_team_id(1); // the player's team, i.e. hostile to the BlackSaber1
    }

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);
    startRdf->set_bullet_id_counter(1);
    startRdf->set_pickable_id_counter(1);
    return startRdf;
}

AllyGolemVisionRun runAllyGolemVisionScenario(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, const float inPlayerX, const float inBsX, const float inGolemX, const NpcGoal inBsGoal, const bool inWithGolem, const float inBlockerX, const bool inWithBlocker, const int inLoopRdfCnt, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto* startRdf = mockAllyGolemVisionStartRdf(theAllocator, inPlayerX, inBsX, inGolemX, inBsGoal, inWithGolem, inBlockerX, inWithBlocker);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    auto chSpecies = globalPrimitiveConsts->ch_species();
    const auto bsSpecies = chSpecies.blacksaber1();
    const auto golemSpecies = chSpecies.golem();
    const auto blockerSpecies = chSpecies.policeman1();

    AllyGolemVisionRun result;
    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int loopRdfCnt = outerTimerRdfId + inLoopRdfCnt;
    int newChaserRdfId = 0;
    while (outerTimerRdfId < loopRdfCnt) {
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, 0, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        auto steppedRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId + 1);
        JPH_ASSERT(nullptr != steppedRdf);

        const NpcCharacterDownsync* bsNpc = nullptr;
        const CharacterDownsync* golemChd = nullptr;
        const CharacterDownsync* blockerChd = nullptr;
        for (int i = 0; i < steppedRdf->npc_count(); i++) {
            auto& npc = steppedRdf->npcs(i);
            if (bsSpecies == npc.chd().species_id()) {
                bsNpc = &npc;
            } else if (golemSpecies == npc.chd().species_id()) {
                golemChd = &(npc.chd());
            } else if (blockerSpecies == npc.chd().species_id()) {
                blockerChd = &(npc.chd());
            }
        }
        JPH_ASSERT(nullptr != bsNpc);
        auto& bsChd = bsNpc->chd();

        /*
        [REMINDER] Probe the occlusion TEAM rule on the live downsyncs. The other-team half cannot be asserted
        behaviourally: an other-team blocker is necessarily NEARER than the target it hides, and target selection keeps
        the nearest opponent ("bestVisionAlignmentForOppo"), so the blocker wins the lock slot whether or not it occludes.
        */
        if (!result.teamRuleProbed) {
            const CharacterDownsync* playerChd = &(steppedRdf->players(0).chd());
            result.probedAllyIsTeammate = VisionRayCastBodyFilter::isSameTeamChdPair(&bsChd, golemChd);
            result.probedOppoIsTeammate = VisionRayCastBodyFilter::isSameTeamChdPair(&bsChd, blockerChd);
            result.probedPlayerIsTeammate = VisionRayCastBodyFilter::isSameTeamChdPair(&bsChd, playerChd);
            result.teamRuleProbed = true;
        }

        if (0 != bsChd.locking_on_ud()) result.sawLockedOn = true;
        if (CharacterState::Walking == bsChd.ch_state()) result.sawWalking = true;
        if (bsChd.x() < result.minBsX) result.minBsX = bsChd.x();
        const float absBsOffset = std::abs(bsChd.x() - inBsX);
        if (result.maxAbsBsXOffsetFromSpawn < absBsOffset) result.maxAbsBsXOffsetFromSpawn = absBsOffset;
        if (nullptr != golemChd) {
            const float absGolemOffset = std::abs(golemChd->x() - inGolemX);
            if (result.maxAbsGolemXOffsetFromSpawn < absGolemOffset) result.maxAbsGolemXOffsetFromSpawn = absGolemOffset;
        }
        outerTimerRdfId++;
    }

    theAllocator->Reset();
    reusedBattle->Clear();
    return result;
}

static void requireAllyGolemVision(const bool cond, const char* msg) {
    if (cond) return;
    std::cerr << "Failed TestCase59: " << msg << std::endl;
    exit(1);
}

bool runTestCase59(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& inUnusedHulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    std::vector<float> flatFloor = { -400, 0, -400, 100, 400, 100, 400, 0 };
    std::vector<std::vector<float>> flatHulls = { flatFloor };

    // [PHASE-1] The reported bug: same-team Golem right behind/beside the BlackSaber1. The player must still be acquired.
    AllyGolemVisionRun nearGolem = runAllyGolemVisionScenario(reusedBattle, flatHulls, +5.0f, +50.0f, +70.0f, NpcGoal::NHuntThenIdle, true, 0.0f, false, 240, inSingleJoinIndex, theAllocator);
    requireAllyGolemVision(nearGolem.sawLockedOn, "BlackSaber1 never acquired the player through a same-team Golem at +70");
    requireAllyGolemVision(nearGolem.sawWalking, "BlackSaber1 never walked towards the player through a same-team Golem at +70");
    requireAllyGolemVision(nearGolem.minBsX < 40.0f, "BlackSaber1 did not close the distance to the player through a same-team Golem at +70");

    // A Golem whose legs overlap the BlackSaber1 itself must be just as harmless.
    AllyGolemVisionRun overlappingGolem = runAllyGolemVisionScenario(reusedBattle, flatHulls, +5.0f, +50.0f, +50.0f, NpcGoal::NHuntThenIdle, true, 0.0f, false, 240, inSingleJoinIndex, theAllocator);
    requireAllyGolemVision(overlappingGolem.sawLockedOn, "BlackSaber1 never acquired the player through a same-team Golem spawned on top of it");
    requireAllyGolemVision(overlappingGolem.minBsX < 40.0f, "BlackSaber1 could not walk out of a same-team Golem spawned on top of it");

    // [PHASE-2] Same-team contacts stay sensors: no displacement in either direction. Both characters are parked
    // (idle goal) and the player is behind them, i.e. outside both vision frustums, so only contact response could
    // move them.
    AllyGolemVisionRun noPush = runAllyGolemVisionScenario(reusedBattle, flatHulls, +300.0f, +50.0f, +50.0f, NpcGoal::NIdle, true, 0.0f, false, 180, inSingleJoinIndex, theAllocator);
    requireAllyGolemVision(!noPush.sawLockedOn, "an out-of-vision player was acquired in the no-push case");
    requireAllyGolemVision(noPush.maxAbsBsXOffsetFromSpawn < 0.5f, "a same-team Golem pushed the idle BlackSaber1");
    requireAllyGolemVision(noPush.maxAbsGolemXOffsetFromSpawn < 0.5f, "the BlackSaber1 pushed the idle same-team Golem");

    // [PHASE-3] No regression on real occlusion: a wall between them must still hide the player.
    std::vector<float> wallBetween = { +16, 100, +16, 200, +30, 200, +30, 100 };
    std::vector<std::vector<float>> walledHulls = { flatFloor, wallBetween };
    AllyGolemVisionRun wallOccluded = runAllyGolemVisionScenario(reusedBattle, walledHulls, +5.0f, +50.0f, 0.0f, NpcGoal::NHuntThenIdle, false, 0.0f, false, 240, inSingleJoinIndex, theAllocator);
    requireAllyGolemVision(!wallOccluded.sawLockedOn, "BlackSaber1 acquired the player through a wall");
    requireAllyGolemVision(!wallOccluded.sawWalking, "BlackSaber1 walked at the player through a wall");
    requireAllyGolemVision(wallOccluded.maxAbsBsXOffsetFromSpawn < 0.5f, "BlackSaber1 moved despite the player being hidden by a wall");

    // [PHASE-4] The other half of the rule, on live user data: an other-team character (the team-1 "Policeman1" at
    // +22) and a player stay barriers, an ally Golem and any non-character body do not. This scene has all three
    // characters, hence the probe runs here.
    AllyGolemVisionRun teamRule = runAllyGolemVisionScenario(reusedBattle, flatHulls, +5.0f, +50.0f, +70.0f, NpcGoal::NHuntThenIdle, true, +22.0f, true, 24, inSingleJoinIndex, theAllocator);
    requireAllyGolemVision(teamRule.teamRuleProbed, "the vision-occlusion team rule was never probed");
    requireAllyGolemVision(teamRule.probedAllyIsTeammate, "a same-team Golem is not classified as a teammate");
    requireAllyGolemVision(!teamRule.probedOppoIsTeammate, "an other-team character is misclassified as a teammate (it must stay a vision barrier)");
    requireAllyGolemVision(!teamRule.probedPlayerIsTeammate, "the player is misclassified as a teammate (it must stay a vision barrier)");
    // ... and the same scene must still behave: the BlackSaber1 fights the nearest other-team character instead of freezing.
    requireAllyGolemVision(teamRule.sawLockedOn, "BlackSaber1 acquired nothing with both an ally Golem and an other-team character in front of it");

    std::cout << "Passed TestCase59: occlusion by characters is team-scoped (nearGolem.minBsX=" << nearGolem.minBsX
              << ", overlapGolem.minBsX=" << overlappingGolem.minBsX << ", wallOccluded.minBsX=" << wallOccluded.minBsX
              << ", allyIsTeammate=" << (teamRule.probedAllyIsTeammate ? "yes" : "no")
              << ", oppoIsTeammate=" << (teamRule.probedOppoIsTeammate ? "yes" : "no")
              << ", playerIsTeammate=" << (teamRule.probedPlayerIsTeammate ? "yes" : "no") << ")\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

bool runTestCase60(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator);
bool runTestCase61(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator);
bool runTestCase62(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator);
bool runTestCase63(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator);
bool runTestCase64(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator);
bool runTestCase65(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator);
bool runTestCase67(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator);
bool runTestCase68(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator);
bool runTestCase69(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator);
bool runTestCase70(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator);

RenderFrame* mockAimingRayLatchTestRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto* startRdf = TestHelper::NewPreallocatedRdf(1, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;
    uint32_t pickableIdCounter = 1;
    auto characterConfigs = globalConfigConsts->character_configs();

    /* Target: inside the map's ground box (|x| <= 100), 60 px from the shooter so the pistol fires immediately. */
    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-30);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_x(0);
    playerCh1->set_q_y(0);
    playerCh1->set_q_z(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_x(0);
    playerCh1->set_aiming_q_y(0);
    playerCh1->set_aiming_q_z(0);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(0);
    playerCh1->set_vel_y(0);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_mp(cc1.mp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_x(0);
    player1->set_revival_q_y(0);
    player1->set_revival_q_z(0);
    player1->set_revival_q_w(1);

    /* Shooter: the species that actually aims ("AimingRayAtTarget" plus the "aiming_q" its reaction writes). */
    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NPatrol);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.blackshooter2();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(30);
    npcCh1->set_y(100);
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_x(0);
    npcCh1->set_q_y(1);
    npcCh1->set_q_z(0);
    npcCh1->set_q_w(0);
    npcCh1->set_aiming_q_x(0);
    npcCh1->set_aiming_q_y(0);
    npcCh1->set_aiming_q_z(0);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_vel_x(0);
    npcCh1->set_vel_y(0);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_mp(npcCc1.mp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(3);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);
    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);
    startRdf->set_trigger_count(0);

    return startRdf;
}

void initTest70Data(WsReq* initializerMapData, std::vector<std::vector<float>>& hulls, google::protobuf::Arena* theAllocator) {
    auto startRdf = mockAimingRayLatchTestRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
}

/*
The shooter commits for the pistol's whole 136-rdf recovery (120 of them a held wind-up) while the target keeps
moving, so this covers the case the client sees: the aiming ray and the arm must keep showing the direction the
round was launched with, not where the target drifted to. Runs as its own battle because it leaves a shooter mid-
fight; see the call site for why it is ordered last.
*/
bool runTestCase71(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest70Data(initializerMapData, hulls, theAllocator);
    FrontendBattle* aimingRayBattle = static_cast<FrontendBattle*>(FRONTEND_CreateBattle(512, true));
    aimingRayBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    /* Long enough for the whole commitment plus the round's 226-rdf lifetime, short enough to end idle. */
    int loopRdfCnt = 620;

    int newChaserRdfId = 0;
    const uint64_t jumpCmd = BaseBattleCollisionFilter::encodeInput(0, 0, 1, 0, 0, 0, 0, 0, 0, 0);

    bool fired = false;
    int fireRdfId = -1;
    uint64_t currShotUd = 0;
    int shotsSeen = 0;
    float lockedAim[4] = { 0, 0, 0, 1 };
    float shotDirX = 0, shotDirY = 0;
    float refNpcX = 0, refNpcY = 0, refTargetX = 0, refTargetY = 0;
    int committedRdfCnt = 0, aimDriftRdfCnt = 0, rayRdfCnt = 0, rayMismatchRdfCnt = 0, rayGapRdfCnt = 0;
    int unlockedNonIdentityAimRdfCnt = 0, spawnAimMismatchRdfCnt = 0, lastNpcLiveRoundRdfId = 0;
    int fleeStampedDuringCommitRdfCnt = 0, rayWithoutIntentRdfCnt = 0, intentLostDuringCommitRdfCnt = 0;
    bool currShotAlive = false;
    bool currRdfHadRay = false;
    float maxTargetAngularTravelDeg = 0;

    while (loopRdfCnt > outerTimerRdfId) {
        /* The target has to KEEP MOVING while the shooter is committed, otherwise "the aim stays put" is vacuous. */
        /* Two windows: one inside the wind-up, one after the commitment ends, so the "no lock -> no stale aim" invariant
        is exercised while the target is out of sight. */
        const bool targetShouldMove = fired && ((fireRdfId < outerTimerRdfId && outerTimerRdfId < fireRdfId + 120)
            || (fireRdfId + 150 < outerTimerRdfId && outerTimerRdfId < fireRdfId + 560));
        uint64_t inSingleInput = targetShouldMove ? jumpCmd : 0;
        bool cmdInjected = FRONTEND_UpsertSelfCmd(aimingRayBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase71/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(aimingRayBattle);

        RenderFrame* outerTimerRdf = aimingRayBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        StepResult* stepResult = aimingRayBattle->stepResultBuffer.GetByFrameId(outerTimerRdfId);
        const CharacterDownsync& npcChd = outerTimerRdf->npcs(0).chd();
        const CharacterDownsync& p1Chd = outerTimerRdf->players(0).chd();
        const uint64_t npcUd = BaseBattleCollisionFilter::calcNpcUserData(outerTimerRdf->npcs(0).id());

        /*
        Mirrors the aiming-ray gate of "FrontendBattle::postStepSingleChdStateCorrection" for this step result: an
        active skill still inside its bullet startup window shows the ray unconditionally; otherwise the lock and the
        goal copied from the previous rdf (the emission runs before the reaction of the same step) plus this rdf's
        facing and the target's previous-rdf position decide. The facing, hp and ch_state are this rdf's.
        */
        bool expectedAimingRayWanted = false;
        if (0 < npcChd.hp() && CharacterState::Dying != npcChd.ch_state()) {
            if (globalPrimitiveConsts->no_skill() != npcChd.active_skill_id() && globalPrimitiveConsts->no_skill_hit() != npcChd.active_skill_hit()) {
                const Skill* activeSkill = nullptr;
                const BulletConfig* activeBlConfig = nullptr;
                aimingRayBattle->FindBulletConfig(npcChd.active_skill_id(), npcChd.active_skill_hit(), activeSkill, activeBlConfig, globalConfigConsts->skill_configs());
                expectedAimingRayWanted = (nullptr != activeBlConfig && npcChd.frames_in_ch_state() <= activeBlConfig->startup_frames());
            }
            const RenderFrame* prevRdf = aimingRayBattle->rdfBuffer.GetByFrameId(outerTimerRdfId - 1);
            if (!expectedAimingRayWanted && nullptr != prevRdf) {
                const NpcCharacterDownsync& prevNpc = prevRdf->npcs(0);
                const CharacterDownsync& prevNpcChd = prevNpc.chd();
                const bool prevGoalIsHunting = (NpcGoal::NHuntThenIdle == prevNpc.goal_as_npc() || NpcGoal::NHuntThenPatrol == prevNpc.goal_as_npc()
                    || NpcGoal::NHuntThenFollowAlly == prevNpc.goal_as_npc() || NpcGoal::NIdleIfGoHuntingThenPatrol == prevNpc.goal_as_npc()
                    || NpcGoal::NHuntThenPathPatrol == prevNpc.goal_as_npc() || NpcGoal::NIdleIfGoHuntingThenPathPatrol == prevNpc.goal_as_npc());
                if (prevGoalIsHunting && 0 != prevNpcChd.locking_on_ud()) {
                    const CharacterDownsync* lockingOnChd = nullptr;
                    for (int j = 0; j < prevRdf->players_size(); ++j) {
                        if (BaseBattleCollisionFilter::calcPlayerUserData(prevRdf->players(j).join_index()) == prevNpcChd.locking_on_ud()) {
                            lockingOnChd = &(prevRdf->players(j).chd());
                            break;
                        }
                    }
                    if (nullptr == lockingOnChd) {
                        for (int j = 0; j < prevRdf->npcs_size(); ++j) {
                            if (BaseBattleCollisionFilter::calcNpcUserData(prevRdf->npcs(j).id()) == prevNpcChd.locking_on_ud()) {
                                lockingOnChd = &(prevRdf->npcs(j).chd());
                                break;
                            }
                        }
                    }
                    if (nullptr != lockingOnChd) {
                        Quat nextChdQ;
                        Vec3 nextChdFacing;
                        BaseBattleCollisionFilter::calcChdFacing(npcChd, nextChdQ, nextChdFacing);
                        const Vec3 relativePosToLockingOnUd(lockingOnChd->x() - npcChd.x(), lockingOnChd->y() - npcChd.y(), lockingOnChd->z() - npcChd.z());
                        expectedAimingRayWanted = (0 < relativePosToLockingOnUd.Dot(nextChdFacing));
                    }
                }
            }
        }
        for (int k = 0; k < stepResult->aiming_ray_count(); k++) {
            if (npcUd != stepResult->aiming_rays(k).offender_ud()) continue;
            if (!expectedAimingRayWanted) ++rayWithoutIntentRdfCnt;
        }
        /* The intent must survive the whole commitment. */
        if (fired && 0 < npcChd.frames_to_recover() && !expectedAimingRayWanted) ++intentLostDuringCommitRdfCnt;

        for (int i = 0; i < outerTimerRdf->bullet_count(); i++) {
            const Bullet& bl = outerTimerRdf->bullets(i);
            if (globalPrimitiveConsts->terminating_bullet_id() == bl.id()) break;
            if (npcUd != bl.offender_ud() || currShotUd == bl.ud()) continue;
            const float shotSpeed = std::sqrt(bl.vel_x() * bl.vel_x() + bl.vel_y() * bl.vel_y());
            if (BaseBattle::IsLengthNearZero(shotSpeed)) continue;
            /* A fresh round: this rdf's aim is the one it keeps, so it becomes the reference for the whole commitment. */
            currShotUd = bl.ud();
            ++shotsSeen;
            lockedAim[0] = npcChd.aiming_q_x();
            lockedAim[1] = npcChd.aiming_q_y();
            lockedAim[2] = npcChd.aiming_q_z();
            lockedAim[3] = npcChd.aiming_q_w();
            shotDirX = bl.vel_x() / shotSpeed;
            shotDirY = bl.vel_y() / shotSpeed;
            /* The aim the frame reports has to explain the round launched in that same frame -- a reset that lands on
            the firing rdf would leave the gun reading straight while the round leaves at the committed angle. */
            {
                const JPH::Quat facingQ = (0 < npcChd.q_x()) ? JPH::Quat::sIdentity() : JPH::Quat::sRotation(JPH::Vec3::sAxisY(), JPH_PI);
                const JPH::Quat aimQ(npcChd.aiming_q_x(), npcChd.aiming_q_y(), npcChd.aiming_q_z(), npcChd.aiming_q_w());
                const JPH::Vec3 aimDir = (aimQ * facingQ) * JPH::Vec3(1, 0, 0);
                const float aimLen = std::sqrt(aimDir.GetX() * aimDir.GetX() + aimDir.GetY() * aimDir.GetY());
                if (BaseBattle::IsLengthNearZero(aimLen) || (aimDir.GetX() / aimLen) * shotDirX + (aimDir.GetY() / aimLen) * shotDirY < 0.9999f) {
                    ++spawnAimMismatchRdfCnt;
                }
            }
            refNpcX = npcChd.x();
            refNpcY = npcChd.y();
            refTargetX = p1Chd.x();
            refTargetY = p1Chd.y();
            if (!fired) {
                fired = true;
                fireRdfId = outerTimerRdfId;
            }
            break;
        }

        /* Is the round this test locked onto still present in this rdf's snapshot? */
        currShotAlive = false;
        int npcLiveRounds = 0;
        for (int i = 0; i < outerTimerRdf->bullet_count(); i++) {
            const Bullet& bl = outerTimerRdf->bullets(i);
            if (globalPrimitiveConsts->terminating_bullet_id() == bl.id()) break;
            if (npcUd == bl.offender_ud()) ++npcLiveRounds;
            if (npcUd == bl.offender_ud() && 0 != currShotUd && currShotUd == bl.ud()) currShotAlive = true;
        }

        if (fired && 0 < npcChd.frames_to_recover()) {
            ++committedRdfCnt;
            currRdfHadRay = false;
            if (lockedAim[0] != npcChd.aiming_q_x() || lockedAim[1] != npcChd.aiming_q_y() || lockedAim[2] != npcChd.aiming_q_z() || lockedAim[3] != npcChd.aiming_q_w()) {
                ++aimDriftRdfCnt;
            }
            /* How far a live-tracked aim would have swung away from the launched round by now. */
            const float d0x = refTargetX - refNpcX, d0y = refTargetY - refNpcY;
            const float d1x = p1Chd.x() - npcChd.x(), d1y = p1Chd.y() - npcChd.y();
            const float l0 = std::sqrt(d0x * d0x + d0y * d0y), l1 = std::sqrt(d1x * d1x + d1y * d1y);
            if (!BaseBattle::IsLengthNearZero(l0) && !BaseBattle::IsLengthNearZero(l1)) {
                float cosAng = (d0x * d1x + d0y * d1y) / (l0 * l1);
                if (1.0f < cosAng) cosAng = 1.0f;
                if (-1.0f > cosAng) cosAng = -1.0f;
                const float angDeg = std::acos(cosAng) * 57.29578f;
                if (maxTargetAngularTravelDeg < angDeg) maxTargetAngularTravelDeg = angDeg;
            }
            for (int k = 0; k < stepResult->aiming_ray_count(); k++) {
                const AimingRay& ray = stepResult->aiming_rays(k);
                if (npcUd != ray.offender_ud()) continue;
                float dx = ray.ed_x() - ray.st_x(), dy = ray.ed_y() - ray.st_y();
                const float len = std::sqrt(dx * dx + dy * dy);
                if (BaseBattle::IsLengthNearZero(len)) continue;
                ++rayRdfCnt;
                currRdfHadRay = true;
                if ((dx / len) * shotDirX + (dy / len) * shotDirY < 0.9999f) ++rayMismatchRdfCnt;
            }
            /* The aiming ray belongs to the whole skill: losing sight of the target mid-commitment must not blank it. */
            if (!currRdfHadRay) ++rayGapRdfCnt;
        }

        /* A committed shot is not a flee: declaring one would stamp the flee anchor and send the NPC running -- with the
        aiming ray -- the moment its recovery ends. */
        if (fired && 0 < npcChd.frames_to_recover() && outerTimerRdf->npcs(0).last_fled_rdf_id() == outerTimerRdfId) {
            ++fleeStampedDuringCommitRdfCnt;
        }

        /* Once the commitment is over and the shooter has no lock, its aim must be back to identity -- a stale
        "aiming_q" would otherwise be inherited by whatever it fires next. */
        if (0 < npcLiveRounds) lastNpcLiveRoundRdfId = outerTimerRdfId;
        /* The reaction only re-evaluates on its own vision cadence, so allow a generous settle window after the last
        live round before requiring the aim to be back at identity. */
        if (outerTimerRdfId > lastNpcLiveRoundRdfId + 60 && 0 == npcChd.locking_on_ud() && 0 == npcChd.frames_to_recover()) {
            if (0 != npcChd.aiming_q_x() || 0 != npcChd.aiming_q_y() || 0 != npcChd.aiming_q_z() || 1 != npcChd.aiming_q_w()) {
                ++unlockedNonIdentityAimRdfCnt;
            }
        }
        outerTimerRdfId++;
    }

    std::cout << "TestCase71/shotsSeen=" << shotsSeen << ", firstFireRdfId=" << fireRdfId
              << ", committedRdfCnt=" << committedRdfCnt << ", aimDriftRdfCnt=" << aimDriftRdfCnt
              << ", raysSeen=" << rayRdfCnt << ", rayGapRdfCnt=" << rayGapRdfCnt << ", rayMismatchRdfCnt=" << rayMismatchRdfCnt
              << ", unlockedNonIdentityAimRdfCnt=" << unlockedNonIdentityAimRdfCnt << ", spawnAimMismatchRdfCnt=" << spawnAimMismatchRdfCnt
              << ", fleeStampedDuringCommitRdfCnt=" << fleeStampedDuringCommitRdfCnt
              << ", rayWithoutIntentRdfCnt=" << rayWithoutIntentRdfCnt << ", intentLostDuringCommitRdfCnt=" << intentLostDuringCommitRdfCnt
              << ", maxTargetAngularTravelDeg=" << maxTargetAngularTravelDeg << std::endl;

    JPH_ASSERT(fired);
    JPH_ASSERT(100 < committedRdfCnt);         /* the pistol's 136-rdf commitment */
    JPH_ASSERT(5 < maxTargetAngularTravelDeg); /* the target really swung through the wind-up */
    JPH_ASSERT(0 == aimDriftRdfCnt);           /* "aiming_q" is latched while committed */
    JPH_ASSERT(0 < rayRdfCnt);                 /* an aiming ray was actually drawn */
    JPH_ASSERT(0 == rayGapRdfCnt);             /* drawn for every committed rdf, even once the target leaves sight */
    JPH_ASSERT(0 == unlockedNonIdentityAimRdfCnt); /* unlocked + recovered + nothing in flight => identity aim */
    JPH_ASSERT(0 == spawnAimMismatchRdfCnt);    /* the reported aim explains the round launched in that frame */
    JPH_ASSERT(0 == fleeStampedDuringCommitRdfCnt); /* a committed shot never declares a flee */
    JPH_ASSERT(0 == rayWithoutIntentRdfCnt);    /* no ray without the aiming-ray gate holding */
    JPH_ASSERT(0 == intentLostDuringCommitRdfCnt); /* and the intent survives the whole commitment */
    JPH_ASSERT(0 == rayMismatchRdfCnt);        /* and it still points along the round that was launched */

    std::cout << "Passed TestCase71: Aiming ray stays on the launched round through the wind-up" << std::endl;
    theAllocator->Reset();
    APP_DestroyBattle(aimingRayBattle);

    return true;
}
/*
Looks a character config up by species id. It walks the map instead of hashing because "globalConfigConsts" is parsed
inside "joltc.dll" while this test binary is a separate module, and "google::protobuf::Map" hashing is seeded per module --
a cross-module "find" silently misses. Iteration only walks buckets, so it is safe here.
*/
const CharacterConfig* findCharacterConfigLinear(const uint32_t speciesId) {
    if (nullptr == globalConfigConsts) return nullptr;
    for (const auto& pair : globalConfigConsts->character_configs()) {
        if (pair.second.species_id() == speciesId) return &(pair.second);
    }
    return nullptr;
}

static bool isAirborneState(const CharacterState chState) {
    return InAirIdle1ByJump == chState || InAirIdle2ByJump == chState || InAirIdle1ByWallJump == chState || InAirIdle1BySlipJump == chState || InAirDashing == chState || InAirWalking == chState;
}

RenderFrame* mockAirMobilityStartRdf(google::protobuf::Arena* theAllocator, const uint32_t speciesId, const CharacterConfig& cc) {
    auto* startRdf = TestHelper::NewPreallocatedRdf(1, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());

    auto* player = startRdf->mutable_players(0);
    auto* chd = player->mutable_chd();
    chd->set_x(0);
    chd->set_y(100); // Above the shared floor: the landing is what materializes the claim-keyed caps.
    chd->set_speed(cc.speed());
    chd->set_ch_state(CharacterState::InAirIdle1NoJump);
    chd->set_frames_to_recover(0);
    chd->set_q_x(0);
    chd->set_q_y(0);
    chd->set_q_z(0);
    chd->set_q_w(1);
    chd->set_aiming_q_x(0);
    chd->set_aiming_q_y(0);
    chd->set_aiming_q_z(0);
    chd->set_aiming_q_w(1);
    chd->set_vel_x(0);
    chd->set_vel_y(0);
    chd->set_vel_z(0);
    chd->set_hp(cc.hp());
    chd->set_mp(cc.mp());
    chd->set_species_id(speciesId);
    chd->set_bullet_team_id(1);
    player->set_join_index(1);
    player->set_revival_x(chd->x());
    player->set_revival_y(chd->y());
    player->set_revival_q_w(1);
    return startRdf;
}

struct AirMobilityObservation {
    int airJumpCapAtLanding = -1;
    int airDashCapAtLanding = -1;
    bool airJumpSeen = false;
    bool airDashSeen = false;
    int airJumpQuotaAfter = -1;
    int airDashQuotaAfter = -1;
};

/*
One arena loadout end to end: land (the landing materializes the claim-keyed caps), ground jump, then one airborne press --
"airPressBtnE" makes it an air dash, otherwise an air jump. The ground jump is retried with press/release pairs because the
landing owns some recovery frames, and every attempt has to be a fresh BtnA rising edge.
*/
static AirMobilityObservation runAirMobilityCase(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, const int inSingleJoinIndex, google::protobuf::Arena* theAllocator, const uint32_t speciesId, const uint64_t claimBits, const bool airPressBtnE) {
    AirMobilityObservation ret;
    const CharacterConfig* cc = findCharacterConfigLinear(speciesId);
    JPH_ASSERT(nullptr != cc);

    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(mockAirMobilityStartRdf(theAllocator, speciesId, *cc));

    /*
    Seeds the claim bits the way "SteamOnlineMapController" does for a real online battle: a per-ud
    "CharacterBattleSpecificConfig" rather than a per-species table.
    */
    auto* battleSpecificConfig = initializerMapData->mutable_battle_specific_config();
    (*battleSpecificConfig->mutable_character_overrides())[BaseBattleCollisionFilter::calcPlayerUserData(1)].set_skill_tree_state(claimBits);

    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    const int startRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int maxRdfId = startRdfId + 10 * globalPrimitiveConsts->battle_dynamics_fps();
    const uint64_t jumpCmd = BaseBattleCollisionFilter::encodeInput(0, 0, 1, 0, 0, 0, 0, 0, 0, 0);
    const uint64_t dashCmd = BaseBattleCollisionFilter::encodeInput(0, 0, 0, 0, 0, 0, 1, 0, 0, 0);

    int phase = 0; // 0: land, 1: ground jump attempts, 2: release, 3: airborne press, 4: observe
    int observeRdfsLeft = 0;
    int newChaserRdfId = 0;
    bool pressNextRdf = true;
    int pressTicksLeft = (1 << globalPrimitiveConsts->input_scale_frames());
    CharacterState prevChState = CharacterState::InvalidChState;
    for (int rdfId = startRdfId; rdfId < maxRdfId; rdfId++) {
        uint64_t inSingleInput = 0;
        if (1 == phase) {
            // Press/release windows of a few rdfs each: a single-rdf press can be swallowed by the input pipeline, and every
            // new attempt still has to be a fresh BtnA rising edge.
            inSingleInput = (pressNextRdf ? jumpCmd : 0);
            if (0 == --pressTicksLeft) {
                pressNextRdf = !pressNextRdf;
                pressTicksLeft = (1 << globalPrimitiveConsts->input_scale_frames());
            }
            if (isAirborneState(prevChState)) {
                phase = 2;
                pressNextRdf = false;
                pressTicksLeft = (1 << globalPrimitiveConsts->input_scale_frames());
            }
        } else if (2 == phase) {
            inSingleInput = 0;
            if (0 == --pressTicksLeft) {
                phase = 3;
                pressNextRdf = true;
                pressTicksLeft = (1 << globalPrimitiveConsts->input_scale_frames());
            }
        } else if (3 == phase) {
            inSingleInput = (pressNextRdf ? (airPressBtnE ? dashCmd : jumpCmd) : 0);
            if (0 == --pressTicksLeft) {
                pressNextRdf = !pressNextRdf;
                pressTicksLeft = (1 << globalPrimitiveConsts->input_scale_frames());
            }
            if (!pressNextRdf) { // one press window already sent
                phase = 4;
                observeRdfsLeft = 60;
            }
        }

        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(rdfId);
        const CharacterDownsync& chd = outerTimerRdf->players(0).chd();
        prevChState = chd.ch_state();

        if (InAirIdle2ByJump == chd.ch_state()) ret.airJumpSeen = true;
        if (InAirDashing == chd.ch_state()) ret.airDashSeen = true;

        if (0 == phase) {
            if (CharacterState::Idle1 == chd.ch_state()) {
                ret.airJumpCapAtLanding = static_cast<int>(chd.remaining_air_jump_quota());
                ret.airDashCapAtLanding = static_cast<int>(chd.remaining_air_dash_quota());
                phase = 1;
            }
        } else if (4 == phase) {
            ret.airJumpQuotaAfter = static_cast<int>(chd.remaining_air_jump_quota());
            ret.airDashQuotaAfter = static_cast<int>(chd.remaining_air_dash_quota());
            --observeRdfsLeft;
            if (ret.airJumpSeen || ret.airDashSeen || 0 == observeRdfsLeft) break;
        }
    }

    theAllocator->Reset();
    reusedBattle->Clear();
    return ret;
}

bool runTestCase72(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    [ARENA LOADOUT: BladeGirl] The online ruleset grants her the air-jump and air-dash claim bits. After a terrain landing
    both quotas read 1; the air jump then spends the jump and, because "isolated_air_jump_and_dash_quota" is false for her,
    the dash quota with it.
    */
    const uint32_t speciesId = globalPrimitiveConsts->ch_species().bladegirl();
    const uint64_t claimBits = globalPrimitiveConsts->air_jump_quota_claim_mask() | globalPrimitiveConsts->air_dash_quota_claim_mask();
    AirMobilityObservation obs = runAirMobilityCase(reusedBattle, hulls, inSingleJoinIndex, theAllocator, speciesId, claimBits, false);

    std::cout << "TestCase72/landing caps jump=" << obs.airJumpCapAtLanding << " dash=" << obs.airDashCapAtLanding
              << ", after air jump jump=" << obs.airJumpQuotaAfter << " dash=" << obs.airDashQuotaAfter
              << ", airJumpSeen=" << (obs.airJumpSeen ? "yes" : "no") << std::endl;

    const CharacterConfig* cc = findCharacterConfigLinear(speciesId);
    JPH_ASSERT(nullptr != cc);
    bool ok = (1 == obs.airJumpCapAtLanding && 1 == obs.airDashCapAtLanding && obs.airJumpSeen && 0 == obs.airJumpQuotaAfter);
    ok = ok && (cc->isolated_air_jump_and_dash_quota() ? 1 == obs.airDashQuotaAfter : 0 == obs.airDashQuotaAfter);
    if (!ok) {
        std::cerr << "Failed TestCase72: arena loadout for BladeGirl did not behave as configured" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase72: arena loadout gives BladeGirl one air jump and one air dash, and an air jump spends both\n" << std::endl;
    return true;
}

bool runTestCase73(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    [ARENA LOADOUT: BountyHunter] The same ruleset grants her the air-jump bit only: after a landing the jump quota reads 1
    and the dash quota 0, and an airborne BtnE cannot enter "InAirDashing" -- and it does not spend the jump quota either.
    */
    const uint32_t speciesId = globalPrimitiveConsts->ch_species().bountyhunter();
    const uint64_t claimBits = globalPrimitiveConsts->air_jump_quota_claim_mask();
    AirMobilityObservation obs = runAirMobilityCase(reusedBattle, hulls, inSingleJoinIndex, theAllocator, speciesId, claimBits, true);

    std::cout << "TestCase73/landing caps jump=" << obs.airJumpCapAtLanding << " dash=" << obs.airDashCapAtLanding
              << ", after rejected air dash jump=" << obs.airJumpQuotaAfter << " dash=" << obs.airDashQuotaAfter
              << ", airDashSeen=" << (obs.airDashSeen ? "yes" : "no") << std::endl;

    bool ok = (1 == obs.airJumpCapAtLanding && 0 == obs.airDashCapAtLanding && !obs.airDashSeen && 1 == obs.airJumpQuotaAfter && 0 == obs.airDashQuotaAfter);
    if (!ok) {
        std::cerr << "Failed TestCase73: arena loadout for BountyHunter did not behave as configured" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase73: arena loadout gives BountyHunter one air jump and no air dash\n" << std::endl;
    return true;
}
/*
[SINGLE-SOURCE] At runtime "PbBuilders.EncodePatternFor*" delegates to the engine, but the checked-in "@*Consts.pb"
payloads are authored by "PbConstsWriter", which runs before any engine binary exists and therefore falls back to its own
copy of the bit layout. Every authored key must still be producible by the engine's encoder -- a key the engine cannot
produce never matches at lookup time, and a miss silently falls back to the baseline instead of failing loudly.
*/
static bool isProducibleEncodedPattern(const int32_t key, const bool forInitSkill) {
    const int32_t stateBitSt = 16;
    const int32_t stateBitCnt = (forInitSkill ? 8 : 5); // "currInBlockStun"/"currAtked"/"currParalyzed" only exist for init-skill
    const int32_t bitCeiling = (1 << (stateBitSt + stateBitCnt));
    if (0 != (key & ~(bitCeiling - 1))) return false;
    const int patternId = (key & 0xFFFF);
    for (int32_t m = 0; m < (1 << stateBitCnt); m++) {
        const bool b0 = (0 != (m & 1)), b1 = (0 != (m & 2)), b2 = (0 != (m & 4)), b3 = (0 != (m & 8)), b4 = (0 != (m & 16));
        if (forInitSkill) {
            const bool b5 = (0 != (m & 32)), b6 = (0 != (m & 64)), b7 = (0 != (m & 128));
            if (BaseBattleCollisionFilter::EncodePatternForInitSkill(patternId, b0, b1, b2, b3, b4, b5, b6, b7) == key) return true;
        } else if (BaseBattleCollisionFilter::EncodePatternForCancelTransit(patternId, b0, b1, b2, b3, b4) == key) {
            return true;
        }
    }
    return false;
}

bool runTestCase74(FrontendBattle* inUnusedReusedBattle, std::vector<std::vector<float>>& inUnusedHulls, int inUnusedJoinIndex, google::protobuf::Arena* inUnusedAllocator) {
    int claimCellCnt = 0, claimMissCnt = 0, initSkillCellCnt = 0, initSkillMissCnt = 0, cancelTransitCellCnt = 0, cancelTransitMissCnt = 0;

    for (const auto& pair : globalConfigConsts->character_configs()) {
        const CharacterConfig& cc = pair.second;
        for (const auto& cell : cc.encoded_pattern_skill_tree_claim_mask()) {
            ++claimCellCnt;
            if (!isProducibleEncodedPattern(cell.first, true)) {
                ++claimMissCnt;
                std::cerr << "TestCase74/unproducible claim cell: speciesId=" << cc.species_id() << " key=" << cell.first << std::endl;
            }
        }
        for (const auto& cell : cc.init_skill_transit()) {
            ++initSkillCellCnt;
            if (!isProducibleEncodedPattern(cell.first, true)) {
                ++initSkillMissCnt;
                std::cerr << "TestCase74/unproducible init-skill cell: speciesId=" << cc.species_id() << " key=" << cell.first << std::endl;
            }
        }
    }

    for (const auto& pair : globalConfigConsts->skill_configs()) {
        const Skill& sk = pair.second;
        for (int i = 0; i < sk.hits_size(); i++) {
            for (const auto& cell : sk.hits(i).cancel_transit()) {
                ++cancelTransitCellCnt;
                if (!isProducibleEncodedPattern(cell.first, false)) {
                    ++cancelTransitMissCnt;
                    std::cerr << "TestCase74/unproducible cancel-transit cell: skillId=" << sk.id() << " key=" << cell.first << std::endl;
                }
            }
        }
    }

    std::cout << "TestCase74/claim=" << claimCellCnt << "(miss " << claimMissCnt << "), initSkill=" << initSkillCellCnt << "(miss " << initSkillMissCnt
              << "), cancelTransit=" << cancelTransitCellCnt << "(miss " << cancelTransitMissCnt << ")" << std::endl;

    bool ok = (0 < claimCellCnt && 0 == claimMissCnt && 0 == initSkillMissCnt && 0 == cancelTransitMissCnt);
    if (!ok) {
        std::cerr << "Failed TestCase74: an authored encoded-pattern key is not producible by the engine's encoder" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase74: every authored encoded-pattern key is producible by the engine's encoder\n" << std::endl;
    return true;
}

RenderFrame* mockWolverine1GetUpSummonStartRdf(google::protobuf::Arena* theAllocator) {
    auto* startRdf = mockWolverine1SummonAiStartRdf(theAllocator);
    auto casterChd = startRdf->mutable_npcs(0)->mutable_chd();
    casterChd->set_hp(5);
    casterChd->set_ch_state(CharacterState::GetUp1);
    casterChd->set_frames_to_recover(10);

    auto contrastNpc = startRdf->mutable_npcs(1);
    contrastNpc->set_id(2);
    contrastNpc->set_goal_as_npc(NpcGoal::NIdle);
    auto contrastChd = contrastNpc->mutable_chd();
    contrastChd->CopyFrom(*casterChd);
    contrastChd->set_x(50);
    contrastChd->set_species_id(globalPrimitiveConsts->ch_species().blacksaber1_test_no_vision());
    contrastChd->set_hp(150);

    startRdf->set_npc_count(2);
    startRdf->set_npc_id_counter(3);
    return startRdf;
}

bool runTestCase75(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    [TESTCASE] A cast on the final "GetUp1" frame must survive the automatic "GetUp1 -> Idle1"
    completion path. The passive NPC has identical recovery but cannot cast, providing the ordinary
    get-up contrast in the same deterministic battle without any player-input timing dependency.
    */
    reloadNativeConfigBaseline();
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto* startRdf = mockWolverine1GetUpSummonStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    uint32_t summonSkillId = 0;
    const Skill* summonSkill = nullptr;
    for (auto& [candSkillId, candSkill] : globalConfigConsts->skill_configs()) {
        if (2 <= candSkill.hits_size() && globalPrimitiveConsts->ch_species().none() != candSkill.hits(1).summonee_species_id()) {
            summonSkillId = candSkillId;
            summonSkill = &candSkill;
            break;
        }
    }
    JPH_ASSERT(nullptr != summonSkill);
    JPH_ASSERT(CharacterState::Atk4 == summonSkill->bound_ch_state());
    const int expectedSpawnCnt = 3;

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int castRdfId = outerTimerRdfId + 11;
    const int loopRdfCnt = castRdfId + 140;
    int newChaserRdfId = 0;

    bool bothGetUpBeforeCast = false;
    CharacterState castState = CharacterState::Dimmed;
    CharacterState nextFrameState = CharacterState::Dimmed;
    CharacterState contrastCastState = CharacterState::Dimmed;
    bool contrastNoSkillThroughout = true;
    int contrastGaugeAtEnd = -1;
    int firstWindupRdfId = 0;
    int wallContactRdfId = 0;
    int firstCarrierRdfId = 0;
    int firstSummonRdfId = 0;
    int carrierCntAtCast = -1;
    int carrierCntNextFrame = -1;
    int npcCntAtEnd = -1;
    std::vector<int> npcSpawnRdfIds;

    while (loopRdfCnt > outerTimerRdfId) {
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, 0, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        const auto& casterChd = outerTimerRdf->npcs(0).chd();
        const auto& contrastChd = outerTimerRdf->npcs(1).chd();

        if (castRdfId - 1 == outerTimerRdfId) {
            bothGetUpBeforeCast = (CharacterState::GetUp1 == casterChd.ch_state() && CharacterState::GetUp1 == contrastChd.ch_state());
        }
        if (castRdfId == outerTimerRdfId) {
            castState = casterChd.ch_state();
            contrastCastState = contrastChd.ch_state();
            carrierCntAtCast = 0;
            for (int bi = 0; bi < outerTimerRdf->bullet_count(); ++bi) {
                const auto& bullet = outerTimerRdf->bullets(bi);
                if (globalPrimitiveConsts->terminating_bullet_id() == bullet.id()) break;
                if (summonSkillId == bullet.skill_id() && 1 < bullet.active_skill_hit()) ++carrierCntAtCast;
            }
        }
        if (castRdfId + 1 == outerTimerRdfId) {
            nextFrameState = casterChd.ch_state();
            carrierCntNextFrame = 0;
            for (int bi = 0; bi < outerTimerRdf->bullet_count(); ++bi) {
                const auto& bullet = outerTimerRdf->bullets(bi);
                if (globalPrimitiveConsts->terminating_bullet_id() == bullet.id()) break;
                if (summonSkillId == bullet.skill_id() && 1 < bullet.active_skill_hit()) ++carrierCntNextFrame;
            }
        }

        if (0 == wallContactRdfId && 0 != casterChd.wall_ud()) {
            wallContactRdfId = outerTimerRdfId;
        }
        contrastNoSkillThroughout &= (globalPrimitiveConsts->no_skill() == contrastChd.active_skill_id());
        contrastGaugeAtEnd = contrastChd.super_atk_gauge().quota();

        for (int bi = 0; bi < outerTimerRdf->bullet_count(); ++bi) {
            const auto& bullet = outerTimerRdf->bullets(bi);
            if (globalPrimitiveConsts->terminating_bullet_id() == bullet.id()) break;
            if (summonSkillId != bullet.skill_id()) continue;
            if (1 == bullet.active_skill_hit() && 0 == firstWindupRdfId) {
                firstWindupRdfId = outerTimerRdfId;
            } else if (1 < bullet.active_skill_hit() && 0 == firstCarrierRdfId) {
                firstCarrierRdfId = outerTimerRdfId;
            }
        }

        if (0 == firstSummonRdfId && 3 <= outerTimerRdf->npc_count()) {
            firstSummonRdfId = outerTimerRdfId;
        }
        if ((int)npcSpawnRdfIds.size() < outerTimerRdf->npc_count() - 2) {
            npcSpawnRdfIds.push_back(outerTimerRdfId);
        }
        npcCntAtEnd = outerTimerRdf->npc_count();
        outerTimerRdfId++;
    }

    std::cout << "TestCase75/cast=" << castRdfId << ", firstWindup=" << firstWindupRdfId
              << ", wallContact=" << wallContactRdfId << ", firstCarrier=" << firstCarrierRdfId
              << ", firstSummon=" << firstSummonRdfId << ", npcSpawnRdfs=[";
    for (int k = 0; k < (int)npcSpawnRdfIds.size(); ++k) {
        std::cout << (0 == k ? "" : ", ") << npcSpawnRdfIds[k];
    }
    std::cout << "], castState=" << static_cast<int>(castState)
              << ", nextFrameState=" << static_cast<int>(nextFrameState)
              << ", contrastState=" << static_cast<int>(contrastCastState)
              << ", bothGetUpBeforeCast=" << bothGetUpBeforeCast
              << ", carriersAtCast=" << carrierCntAtCast << ", carriersNext=" << carrierCntNextFrame
              << ", npcCntAtEnd=" << npcCntAtEnd << std::endl;

    JPH_ASSERT(bothGetUpBeforeCast);
    JPH_ASSERT(CharacterState::Atk4 == castState);
    JPH_ASSERT(CharacterState::Atk4 == nextFrameState);
    JPH_ASSERT(CharacterState::Idle1 == contrastCastState);
    JPH_ASSERT(contrastNoSkillThroughout);
    JPH_ASSERT(0 == contrastGaugeAtEnd);
    JPH_ASSERT(castRdfId == firstWindupRdfId);
    JPH_ASSERT(0 == carrierCntAtCast);
    JPH_ASSERT(0 == carrierCntNextFrame);
    JPH_ASSERT(0 != wallContactRdfId && castRdfId < wallContactRdfId);
    JPH_ASSERT(0 != firstCarrierRdfId && wallContactRdfId <= firstCarrierRdfId);
    JPH_ASSERT(castRdfId + 1 < firstCarrierRdfId);
    JPH_ASSERT(0 != firstSummonRdfId && firstCarrierRdfId < firstSummonRdfId);
    JPH_ASSERT(expectedSpawnCnt == (int)npcSpawnRdfIds.size());
    for (int k = 1; k < expectedSpawnCnt; ++k) {
        const int actualGap = npcSpawnRdfIds[k] - npcSpawnRdfIds[k - 1];
        const int expectedGap = summonSkill->hits(k + 1).startup_frames() - summonSkill->hits(k).startup_frames();
        JPH_ASSERT(expectedGap == actualGap);
    }
    JPH_ASSERT(2 + expectedSpawnCnt == npcCntAtEnd);

    std::cout << "Passed TestCase75: GetUp1-completion cast preserves Atk4 and summons only after wall impact\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

bool runTestCase76(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    [TESTCASE] TestCase37 releases "up" before its Def1Broken countdown ends, so its broken exit goes
    through Idle1/Walking. This case keeps "up" held for the whole broken window to assert that
    Def1 -> Def1Broken zeroes the quota and restarts frames_in_ch_state, that Def1Broken -> Def1 is
    direct with the quota replenished, and that releasing "up" cancels Def1 with the quota zeroed and
    frames_in_ch_state restarted.
    */
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest76Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int loopRdfCnt = 320;
    int newChaserRdfId = 0, newUdpLcacIfdId = -1, maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;

    auto characterConfigs = globalConfigConsts->character_configs();
    int firstDef1StartedRdfId = 0;
    int firstDef1BrokenRdfId = 0;
    int firstDef1BrokenRecoveredRdfId = 0;
    int firstDef1CancelledRdfId = 0;
    CharacterState oldP1ChdState = Idle1;

    while (loopRdfCnt > outerTimerRdfId) {
        if (incomingUpsyncSnapshotReqs76Intime.count(outerTimerRdfId)) {
            auto req = incomingUpsyncSnapshotReqs76Intime[outerTimerRdfId];
            auto peerUpsyncSnapshot = req->upsync_snapshot();
            reusedBattle->OnUpsyncSnapshotReceived(req->join_index(), peerUpsyncSnapshot, &newChaserRdfId, &newUdpLcacIfdId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
        }

        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds76, outerTimerRdfId);
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase76/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        auto& p1 = outerTimerRdf->players(0);
        auto& p1Chd = p1.chd();
        auto& p1Cc = characterConfigs.at(p1Chd.species_id());
        CharacterState curState = p1Chd.ch_state();

        if (0 == firstDef1StartedRdfId && Idle1 == oldP1ChdState && Def1 == curState) {
            firstDef1StartedRdfId = outerTimerRdfId;
        }

        if (0 != firstDef1StartedRdfId && 0 == firstDef1BrokenRdfId) {
            if (Def1 == oldP1ChdState && 0 < p1Chd.def1_broken_rdf_countdown()) {
                firstDef1BrokenRdfId = outerTimerRdfId;
                JPH_ASSERT(Def1 == oldP1ChdState);
                JPH_ASSERT(atkedSet.count(curState));
                JPH_ASSERT(0 == p1Chd.remaining_def1_quota());
                JPH_ASSERT(0 == p1Chd.frames_in_ch_state());
                JPH_ASSERT(0 < p1Chd.def1_broken_rdf_countdown());
                JPH_ASSERT(p1Chd.def1_broken_rdf_countdown() == p1Chd.frames_to_recover());
            }
        } else if (0 != firstDef1BrokenRdfId && 0 == firstDef1BrokenRecoveredRdfId) {
            if (!atkedSet.count(curState)) {
                firstDef1BrokenRecoveredRdfId = outerTimerRdfId;
                JPH_ASSERT(Def1 == curState);
                JPH_ASSERT(0 == p1Chd.def1_broken_rdf_countdown());
                JPH_ASSERT(0 == p1Chd.frames_in_ch_state());
                JPH_ASSERT(0 == p1Chd.frames_to_recover());
                JPH_ASSERT(p1Cc.default_def1_quota() == p1Chd.remaining_def1_quota());
                JPH_ASSERT(1 == inSingleInput);
            } else {
                JPH_ASSERT(1 == inSingleInput);
                JPH_ASSERT(0 < p1Chd.def1_broken_rdf_countdown());
            }
        }

        if (0 != firstDef1BrokenRecoveredRdfId && 0 == firstDef1CancelledRdfId) {
            if (Def1 == oldP1ChdState && Def1 != curState) {
                firstDef1CancelledRdfId = outerTimerRdfId;
                JPH_ASSERT(0 == inSingleInput);
                JPH_ASSERT(Idle1 == curState);
                JPH_ASSERT(0 == p1Chd.frames_in_ch_state());
                JPH_ASSERT(0 == p1Chd.remaining_def1_quota());
                JPH_ASSERT(0 == p1Chd.frames_to_recover());
            }
        }

        oldP1ChdState = curState;
        outerTimerRdfId++;
    }

    JPH_ASSERT(0 != firstDef1StartedRdfId);
    JPH_ASSERT(0 != firstDef1BrokenRdfId);
    JPH_ASSERT(0 != firstDef1BrokenRecoveredRdfId);
    JPH_ASSERT(0 != firstDef1CancelledRdfId);
    std::cout << "TestCase76/def1Started=" << firstDef1StartedRdfId << ", def1Broken=" << firstDef1BrokenRdfId
              << ", def1BrokenRecovered=" << firstDef1BrokenRecoveredRdfId
              << ", def1Cancelled=" << firstDef1CancelledRdfId << std::endl;

    std::cout << "Passed TestCase76: Def1Broken returns directly to Def1 with quota replenished while up is held, and releasing up cancels Def1 with quota zeroed\n" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

/*
[CASES] "FrontendBattle::ProduceDownsyncSnapshot" is the frontend's downsync snapshot producer.
Its "DownsyncSnapshot" borrows "ref_rdf" / "ref_step_result" / every "ifd_batch" entry from the
battle's ring buffers (no copy), and "releaseProduceDownsyncSnapshotOwnership" must detach those
pointers without touching the borrowed objects. The public entry point serializes and releases in
one call and must leave the holder empty on both the success and the size-limit-failure paths.

[CASES] Runs on the shared "reusedBattle" (not a battle of its own) and is ordered right after
"runTestCase65": the producer/release rounds then leave their state on the reused battle object,
which the later test cases reuse again.
*/
bool runTestCase66(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    {
        auto* startRdf = mockStartRdf(theAllocator);
        TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
        initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    }
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int newChaserRdfId = 0;
    for (int r = 0; r < 120; ++r) {
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, 0, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_Step(reusedBattle);
    }

    bool ok = true;
    auto check = [&](bool cond, const char* what) {
        if (!cond) {
            std::cerr << "Failed TestCase66: " << what << std::endl;
            ok = false;
        }
    };
    auto sameMsg = [](const google::protobuf::MessageLite& a, const google::protobuf::MessageLite& b) {
        std::string sa, sb;
        return a.SerializeToString(&sa) && b.SerializeToString(&sb) && sa == sb;
    };

    const int edIfdId = BaseBattle::ConvertToDelayedInputFrameId(reusedBattle->timerRdfId);
    const int stIfdId = reusedBattle->lcacIfdId + 1;
    const int refRdfId = BaseBattle::ConvertToFirstUsedRenderFrameId(edIfdId);
    check(0 < edIfdId && stIfdId < edIfdId, "expected a non-empty ifd batch after 120 steps");
    check(refRdfId <= reusedBattle->timerRdfId, "ref rdf must be within the computed range");

    RenderFrame* ringRdf = reusedBattle->rdfBuffer.GetByFrameId(refRdfId);
    StepResult* ringSr = reusedBattle->stepResultBuffer.GetByFrameId(refRdfId);
    check(nullptr != ringRdf && nullptr != ringSr, "ring cells at the ref rdf must exist");
    if (!ok) {
        std::cerr << "Failed TestCase66: cannot proceed without the ring cells" << std::endl;
        exit(1);
    }

    /* Sentinels written into the borrowed objects: they must show up in the holder (proving the borrow)
       and must still be there after the release (proving the release does not touch the borrowed memory). */
    const int64_t savedCountdown = ringRdf->countdown_nanos();
    ringRdf->set_countdown_nanos(0x5A5A5A5A5A5A5A5ALL);
    InputFrameDownsync* firstIfd = reusedBattle->ifdBuffer.GetByFrameId(stIfdId);
    check(nullptr != firstIfd, "first ifd cell must exist");
    if (!ok) {
        exit(1);
    }
    const uint64_t savedUdpConfirmed = firstIfd->udp_confirmed_list();
    firstIfd->set_udp_confirmed_list(0x5A5A5A5A5A5A5A5AULL);

    /* (1) the low-level zero-copy assembly + explicit release */
    DownsyncSnapshot* holderSnap = nullptr;
    reusedBattle->produceDownsyncSnapshotForTest(0, stIfdId, edIfdId, true, refRdfId, &holderSnap);
    check(holderSnap == reusedBattle->getProduceDownsyncSnapshotHolderForTest(), "produce must use the dedicated producer holder");
    check(nullptr != holderSnap, "produce must return the holder");
    if (nullptr != holderSnap) {
        check(DownsyncAct::DA_REGULAR == holderSnap->act(), "act must be DA_REGULAR");
        check(stIfdId == holderSnap->st_ifd_id(), "st_ifd_id must be the batch start");
        check(refRdfId == holderSnap->ref_rdf_id(), "ref_rdf_id must be the ref");
        check(&holderSnap->ref_rdf() == ringRdf, "ref_rdf must borrow the ring cell (no copy)");
        check(&holderSnap->ref_step_result() == ringSr, "ref_step_result must borrow the ring cell (no copy)");
        check(0x5A5A5A5A5A5A5A5ALL == holderSnap->ref_rdf().countdown_nanos(), "borrowed ref_rdf must show the sentinel");
        check(edIfdId - stIfdId == holderSnap->ifd_batch_size(), "ifd_batch size");
        for (int i = 0; i < holderSnap->ifd_batch_size(); ++i) {
            InputFrameDownsync* ringIfd = reusedBattle->ifdBuffer.GetByFrameId(stIfdId + i);
            check(nullptr != ringIfd && &holderSnap->ifd_batch(i) == ringIfd, "ifd_batch entries must borrow the ring cells (no copy)");
        }
        reusedBattle->releaseProduceDownsyncSnapshotOwnershipForTest(holderSnap);
        check(!holderSnap->has_ref_rdf(), "release must detach ref_rdf");
        check(!holderSnap->has_ref_step_result(), "release must detach ref_step_result");
        check(0 == holderSnap->ifd_batch_size(), "release must detach the ifd batch");
        check(0x5A5A5A5A5A5A5A5ALL == ringRdf->countdown_nanos(), "release must not touch the borrowed ref_rdf");
        check(0x5A5A5A5A5A5A5A5AULL == firstIfd->udp_confirmed_list(), "release must not touch the borrowed ifd");
    }
    ringRdf->set_countdown_nanos(savedCountdown);
    firstIfd->set_udp_confirmed_list(savedUdpConfirmed);

    /* (2) the public end-to-end produce: serialize + release, content parity */
    char outgoingBuf[pbBufferSizeLimit];
    long outCnt = pbBufferSizeLimit;
    int outRefRdfId = -1;
    bool produced = reusedBattle->ProduceDownsyncSnapshot(outgoingBuf, &outCnt, &outRefRdfId);
    check(produced, "ProduceDownsyncSnapshot must succeed");
    check(refRdfId == outRefRdfId, "ProduceDownsyncSnapshot must report the ref rdf id");
    check(0 < outCnt && outCnt <= pbBufferSizeLimit, "ProduceDownsyncSnapshot byte count");
    const DownsyncSnapshot* holderAfterProduce = reusedBattle->getProduceDownsyncSnapshotHolderForTest();
    check(!holderAfterProduce->has_ref_rdf() && !holderAfterProduce->has_ref_step_result() && 0 == holderAfterProduce->ifd_batch_size(),
          "public produce must leave the holder empty (released)");

    DownsyncSnapshot parsedLocal;
    DownsyncSnapshot* parsed = &parsedLocal;
    check(produced && outCnt > 0 && parsed->ParseFromArray(outgoingBuf, (int)outCnt), "produced bytes must parse");
    check(DownsyncAct::DA_REGULAR == parsed->act() && stIfdId == parsed->st_ifd_id() && refRdfId == parsed->ref_rdf_id(), "parsed header fields");
    check(sameMsg(parsed->ref_rdf(), *ringRdf), "serialized ref_rdf must equal the ring cell");
    check(sameMsg(parsed->ref_step_result(), *ringSr), "serialized ref_step_result must equal the ring cell");
    check(edIfdId - stIfdId == parsed->ifd_batch_size(), "serialized ifd_batch size");
    for (int i = 0; i < parsed->ifd_batch_size(); ++i) {
        InputFrameDownsync* ringIfd = reusedBattle->ifdBuffer.GetByFrameId(stIfdId + i);
        check(nullptr != ringIfd && sameMsg(parsed->ifd_batch(i), *ringIfd), "serialized ifd_batch entry must equal the ring cell");
    }

    /* (3) the size-limit failure path must also release the borrowed pointers */
    long smallCnt = 1;
    int smallRef = -1;
    bool smallOk = reusedBattle->ProduceDownsyncSnapshot(outgoingBuf, &smallCnt, &smallRef);
    check(!smallOk && 0 == smallCnt, "oversized snapshot must be refused");
    check(!holderAfterProduce->has_ref_rdf() && !holderAfterProduce->has_ref_step_result() && 0 == holderAfterProduce->ifd_batch_size(),
          "failed produce must leave the holder empty (released)");

    /* (4) repeated produce (the holder and its repeated-field capacity are reused) must give identical bytes */
    long outCnt2 = pbBufferSizeLimit;
    int outRefRdfId2 = -1;
    bool produced2 = reusedBattle->ProduceDownsyncSnapshot(outgoingBuf, &outCnt2, &outRefRdfId2);
    check(produced2 && outCnt == outCnt2 && refRdfId == outRefRdfId2, "repeated produce must be identical");

    /* (5) an empty batch still carries the ref */
    reusedBattle->lcacIfdId = edIfdId - 1;
    long emptyCnt = pbBufferSizeLimit;
    int emptyRef = -1;
    bool emptyProduced = reusedBattle->ProduceDownsyncSnapshot(outgoingBuf, &emptyCnt, &emptyRef);
    check(emptyProduced && refRdfId == emptyRef && 0 < emptyCnt, "empty-batch produce must still carry the ref");
    DownsyncSnapshot parsedEmptyLocal;
    DownsyncSnapshot* parsedEmpty = &parsedEmptyLocal;
    check(emptyProduced && parsedEmpty->ParseFromArray(outgoingBuf, (int)emptyCnt) && 0 == parsedEmpty->ifd_batch_size() && refRdfId == parsedEmpty->ref_rdf_id(),
          "empty-batch snapshot must have no ifds and the ref");
    reusedBattle->lcacIfdId = -1;

    /* (6) many produce/release rounds in a row: the holder is reusable every time, every release detaches
       every borrowed pointer, and the battle-lifetime arena stops growing once the batch capacity is warm. */
    const uint64_t arenaSpaceBeforeRounds = reusedBattle->pbSemiPermAllocator.SpaceAllocated();
    for (int round = 0; round < 16; ++round) {
        DownsyncSnapshot* roundSnap = nullptr;
        bool roundProduced = reusedBattle->produceDownsyncSnapshotForTest(0, stIfdId, edIfdId, true, refRdfId, &roundSnap);
        check(roundProduced && nullptr != roundSnap, "a repeated round produce must succeed");
        check(roundSnap == reusedBattle->getProduceDownsyncSnapshotHolderForTest(), "every round must reuse the producer holder");
        check(nullptr != roundSnap && roundSnap->has_ref_rdf() && roundSnap->has_ref_step_result()
              && edIfdId - stIfdId == roundSnap->ifd_batch_size(), "every round must re-borrow the ref cells and the full ifd batch");
        check(nullptr != roundSnap && &roundSnap->ref_rdf() == ringRdf && &roundSnap->ref_step_result() == ringSr,
              "every round must borrow the same ring cells (no copy)");
        reusedBattle->releaseProduceDownsyncSnapshotOwnershipForTest(roundSnap);
        check(!roundSnap->has_ref_rdf() && !roundSnap->has_ref_step_result() && 0 == roundSnap->ifd_batch_size(),
              "every round release must detach all borrowed pointers");
        check(savedCountdown == ringRdf->countdown_nanos() && savedUdpConfirmed == firstIfd->udp_confirmed_list(),
              "no round release may touch the borrowed ring cells");

        long roundCnt = pbBufferSizeLimit;
        int roundRef = -1;
        bool roundPublic = reusedBattle->ProduceDownsyncSnapshot(outgoingBuf, &roundCnt, &roundRef);
        check(roundPublic && refRdfId == roundRef && outCnt == roundCnt, "every round public produce must stay identical");
        check(!reusedBattle->getProduceDownsyncSnapshotHolderForTest()->has_ref_rdf()
              && 0 == reusedBattle->getProduceDownsyncSnapshotHolderForTest()->ifd_batch_size(),
              "every round public produce must leave the holder empty");
    }
    check(arenaSpaceBeforeRounds == reusedBattle->pbSemiPermAllocator.SpaceAllocated(),
          "many produce/release rounds must not grow the battle-lifetime arena");

    /* (7) out-of-range requests are refused cleanly (no null cell gets attached to the holder) */
    DownsyncSnapshot* refused = nullptr;
    bool refusedByRange = reusedBattle->produceDownsyncSnapshotForTest(0, reusedBattle->ifdBuffer.StFrameId - 1, edIfdId, true, refRdfId, &refused);
    check(!refusedByRange && nullptr == refused, "an ifd batch below ifdBuffer.StFrameId must be refused");
    bool refusedByRef = reusedBattle->produceDownsyncSnapshotForTest(0, stIfdId, edIfdId, true, reusedBattle->timerRdfId + 1024, &refused);
    check(!refusedByRef && nullptr == refused, "a ref rdf outside rdfBuffer must be refused");
    check(!reusedBattle->getProduceDownsyncSnapshotHolderForTest()->has_ref_rdf() && 0 == reusedBattle->getProduceDownsyncSnapshotHolderForTest()->ifd_batch_size(),
          "a refused produce must leave the holder untouched");

    int savedTimerRdfId = reusedBattle->timerRdfId;
    reusedBattle->timerRdfId = 0; // early clamped region / missing ref cell -> the public entry must return false cleanly
    long refusedCnt = pbBufferSizeLimit;
    int refusedRef = -1;
    bool refusedProduced = reusedBattle->ProduceDownsyncSnapshot(outgoingBuf, &refusedCnt, &refusedRef);
    check(!refusedProduced && 0 == refusedCnt, "ProduceDownsyncSnapshot must return false when the state cannot be produced");
    check(!holderAfterProduce->has_ref_rdf() && 0 == holderAfterProduce->ifd_batch_size(), "a refused public produce must leave the holder empty");
    reusedBattle->timerRdfId = savedTimerRdfId;

    /* (8) Clear() must release a holder that still has borrowed pointers (the test hook leaves it borrowed) */
    DownsyncSnapshot* leftover = nullptr;
    reusedBattle->produceDownsyncSnapshotForTest(0, stIfdId, edIfdId, true, refRdfId, &leftover);
    check(nullptr != leftover && leftover->has_ref_rdf() && 0 < leftover->ifd_batch_size(), "test-hook produce must leave borrowed pointers attached");
    theAllocator->Reset();
    reusedBattle->Clear();
    check(nullptr != leftover && !leftover->has_ref_rdf() && !leftover->has_ref_step_result() && 0 == leftover->ifd_batch_size(),
          "Clear() must release the producer holder's borrowed pointers");

    if (!ok) {
        std::cerr << "Failed TestCase66: frontend downsync snapshot production (zero-copy / release) mismatch" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase66: frontend downsync snapshot production borrows ring cells and releases them\n" << std::endl;
    return true;
}

static bool probeRigidPrecessionScenario(FrontendBattle* battle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator, float& outMaxRadiusErr, float& outMaxSpeedErr) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto* startRdf = mockSliderTrapTestStartRdf1(theAllocator);
    auto* startTrap = startRdf->mutable_dynamic_traps(0);
    startTrap->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    const float centerX = 0.0f, centerY = 1500.0f, centerZ = 100.0f, radius = 100.0f;
    const float omegaPerAxis = 2.0f * 3.14159265358979323846f * globalPrimitiveConsts->battle_dynamics_fps() / 720.0f; // half orbit over the 360 rdf below
    const Vec3 omega(0.0f, omegaPerAxis, omegaPerAxis); // perpendicular to the initial X radius
    auto* cfg = initializerMapData->add_trap_config_from_tile_list();
    cfg->set_id(startTrap->id());
    cfg->set_tpt(startTrap->tpt());
    cfg->set_box_half_size_x(16.0f);
    cfg->set_box_half_size_y(16.0f);
    cfg->set_init_x(centerX + radius);
    cfg->set_init_y(centerY);
    cfg->set_init_z(centerZ);
    cfg->set_init_q_x(0.0f);
    cfg->set_init_q_y(0.0f);
    cfg->set_init_q_z(0.0f);
    cfg->set_init_q_w(1.0f);
    cfg->set_precession_center_x(centerX);
    cfg->set_precession_center_y(centerY);
    cfg->set_precession_center_z(centerZ);
    cfg->set_init_precession_ang_vel_x(omega.GetX());
    cfg->set_init_precession_ang_vel_y(omega.GetY());
    cfg->set_init_precession_ang_vel_z(omega.GetZ());

    battle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    bool ok = true;
    float maxRadiusErr = 0.0f, maxSpeedErr = 0.0f;
    float maxAbsVelZ = 0.0f;
    int prevFrames = -1;
    for (int i = 0; i < 360; ++i) {
        int newChaserRdfId = 0;
        if (!FRONTEND_UpsertSelfCmd(battle, 0, &newChaserRdfId)) {
            ok = false;
            break;
        }
        FRONTEND_Step(battle);
        auto* rdf = battle->rdfBuffer.GetByFrameId(battle->timerRdfId);
        if (nullptr == rdf || 0 >= rdf->dynamic_trap_count()) {
            ok = false;
            break;
        }
        const auto& tp = rdf->dynamic_traps(0);
        const float dx = tp.x() - centerX;
        const float dy = tp.y() - centerY;
        const float dz = tp.z() - centerZ;
        const float r = std::sqrt(dx * dx + dy * dy + dz * dz);
        const float speed = std::sqrt(tp.vel_x() * tp.vel_x() + tp.vel_y() * tp.vel_y() + tp.vel_z() * tp.vel_z());
        const float radialSpeed = (r > 1.0e-6f ? (dx * tp.vel_x() + dy * tp.vel_y() + dz * tp.vel_z()) / r : 0.0f);
        const float expectedSpeed = omega.Length() * radius;
        maxRadiusErr = std::max(maxRadiusErr, std::fabs(r - radius));
        maxSpeedErr = std::max(maxSpeedErr, std::fabs(speed - expectedSpeed));
        maxAbsVelZ = std::max(maxAbsVelZ, std::fabs(tp.vel_z()));

        if (2 <= i) {
            if (std::fabs(r - radius) > 2.0f || std::fabs(speed - expectedSpeed) > 2.0f || std::fabs(radialSpeed) > 5.0f) ok = false;
            if (TrapState::TpWalking != tp.trap_state()) ok = false;
            if (0.0f != tp.q_x() || 0.0f != tp.q_y() || 0.0f != tp.q_z() || 1.0f != tp.q_w()) ok = false;
        }
        if (prevFrames >= 0 && tp.frames_in_trap_state() < prevFrames) ok = false;
        prevFrames = tp.frames_in_trap_state();
    }
    if (prevFrames <= 0 || maxAbsVelZ <= 0.0f) ok = false;
    outMaxRadiusErr = maxRadiusErr;
    outMaxSpeedErr = maxSpeedErr;
    return ok;
}

static bool probeFerrisWheelTriggerReversal(FrontendBattle* battle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator, bool rigidMode) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto* startRdf = mockTriggerTrapInteractionTestStartRdf(theAllocator);
    auto* startTrap = startRdf->mutable_dynamic_traps(0);
    startTrap->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    auto* triggerCfg = initializerMapData->add_trigger_config_from_tile_list();
    triggerCfg->set_id(startRdf->triggers(0).id());
    triggerCfg->set_trt(startRdf->triggers(0).trt());
    triggerCfg->set_delayed_frames((globalPrimitiveConsts->battle_dynamics_fps() >> 1));
    triggerCfg->set_sub_cycle_trigger_frames(20);
    triggerCfg->set_init_q_x(0);
    triggerCfg->set_init_q_y(0);
    triggerCfg->set_init_q_z(0);
    triggerCfg->set_init_q_w(1);
    triggerCfg->set_quota(12);
    triggerCfg->set_box_half_size_x(30.0f);
    triggerCfg->set_box_half_size_y(50.0f);
    triggerCfg->set_recovery_frames(120);
    triggerCfg->set_new_revival_x(startRdf->triggers(0).x());
    triggerCfg->set_new_revival_y(startRdf->triggers(0).y());

    const float centerX = 128.0f, centerY = 1500.0f, radius = 100.0f, omega = 1.0f;
    auto* cfg = initializerMapData->add_trap_config_from_tile_list();
    cfg->set_id(startTrap->id());
    cfg->set_tpt(startTrap->tpt());
    cfg->set_box_half_size_x(16.0f);
    cfg->set_box_half_size_y(16.0f);
    cfg->set_init_x(centerX + radius);
    cfg->set_init_y(centerY);
    cfg->set_init_z(0.0f);
    cfg->set_init_q_x(0.0f);
    cfg->set_init_q_y(0.0f);
    cfg->set_init_q_z(0.0f);
    cfg->set_init_q_w(1.0f);
    cfg->set_precession_center_x(centerX);
    cfg->set_precession_center_y(centerY);
    cfg->set_precession_center_z(0.0f);
    cfg->set_init_precession_ang_vel_z(omega);
    if (rigidMode) {
        cfg->set_init_spin_ang_vel_x(2.0f);
        cfg->set_init_not_spin(true);
        cfg->set_init_not_com_move(true);
        cfg->set_trigger_reverse_spin(true);
    } else {
        cfg->set_init_not_moving(true);
    }
    cfg->set_subscribes_to_trigger_id(startRdf->triggers(0).id());

    battle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    const int startId = globalPrimitiveConsts->starting_render_frame_id();
    int prevQuota = 12, tickCnt = 0;
    bool ok = true, sawIdleBeforeFirstTick = false;
    for (int rdfId = startId; rdfId < startId + 600 && tickCnt < 2; ++rdfId) {
        int newChaserRdfId = 0;
        uint64_t inSingleInput = getSelfCmdByRdfId(testCmds36, rdfId);
        if (!FRONTEND_UpsertSelfCmd(battle, inSingleInput, &newChaserRdfId)) {
            ok = false;
            break;
        }
        FRONTEND_Step(battle);
        auto* rdf = battle->rdfBuffer.GetByFrameId(rdfId);
        if (nullptr == rdf || 0 >= rdf->dynamic_trap_count() || 0 >= rdf->trigger_count()) {
            ok = false;
            break;
        }
        const auto& tp = rdf->dynamic_traps(0);
        const int quota = rdf->triggers(0).quota();
        const float speed = std::sqrt(tp.vel_x() * tp.vel_x() + tp.vel_y() * tp.vel_y() + tp.vel_z() * tp.vel_z());
        const float angSpeed = std::sqrt(tp.ang_vel_x() * tp.ang_vel_x() + tp.ang_vel_y() * tp.ang_vel_y() + tp.ang_vel_z() * tp.ang_vel_z());
        if (0 == tickCnt && quota == prevQuota) {
            if (TrapState::TpIdle != tp.trap_state() || speed > 1.0f || (rigidMode && angSpeed > 0.01f)) ok = false;
            sawIdleBeforeFirstTick = true;
        }
        if (quota < prevQuota) {
            ++tickCnt;
            const Vec3 radiusVec(tp.x() - centerX, tp.y() - centerY, tp.z());
            const Vec3 baseVel = (Vec3(0, 0, omega)).Cross(radiusVec);
            const float dirDot = tp.vel_x() * baseVel.GetX() + tp.vel_y() * baseVel.GetY() + tp.vel_z() * baseVel.GetZ();
            if (1 == tickCnt) {
                if (TrapState::TpWalking != tp.trap_state() || dirDot <= 0.0f) ok = false;
                if (rigidMode && tp.ang_vel_x() <= 0.0f) ok = false;
            } else {
                if (TrapState::TpWalking != tp.trap_state() || dirDot >= 0.0f) ok = false;
                if (rigidMode && tp.ang_vel_x() >= 0.0f) ok = false;
            }
        }
        prevQuota = quota;
    }
    return ok && sawIdleBeforeFirstTick && 2 == tickCnt;
}

static bool probeRigidSpinPrecession(FrontendBattle* battle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto* startRdf = mockSliderTrapTestStartRdf1(theAllocator);
    auto* startTrap = startRdf->mutable_dynamic_traps(0);
    startTrap->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    const float centerX = 0.0f, centerY = 1500.0f, centerZ = 100.0f, radius = 100.0f;
    const float omegaPerAxis = 2.0f * 3.14159265358979323846f * globalPrimitiveConsts->battle_dynamics_fps() / 720.0f;
    const Vec3 precessionVel(0.0f, omegaPerAxis, omegaPerAxis);
    const float spinSpeed = 2.0f;
    auto* cfg = initializerMapData->add_trap_config_from_tile_list();
    cfg->set_id(startTrap->id());
    cfg->set_tpt(startTrap->tpt());
    cfg->set_box_half_size_x(16.0f);
    cfg->set_box_half_size_y(16.0f);
    cfg->set_init_x(centerX + radius);
    cfg->set_init_y(centerY);
    cfg->set_init_z(centerZ);
    cfg->set_init_q_x(0.0f);
    cfg->set_init_q_y(0.0f);
    cfg->set_init_q_z(0.0f);
    cfg->set_init_q_w(1.0f);
    cfg->set_precession_center_x(centerX);
    cfg->set_precession_center_y(centerY);
    cfg->set_precession_center_z(centerZ);
    cfg->set_init_precession_ang_vel_x(precessionVel.GetX());
    cfg->set_init_precession_ang_vel_y(precessionVel.GetY());
    cfg->set_init_precession_ang_vel_z(precessionVel.GetZ());
    cfg->set_init_spin_ang_vel_x(spinSpeed);

    battle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    bool ok = true;
    float maxRadiusErr = 0.0f, maxSpeedErr = 0.0f, maxSpinErr = 0.0f, maxAbsZDiff = 0.0f;
    const float expectedSpeed = precessionVel.Length() * radius;
    int prevFrames = -1;
    for (int i = 0; i < 360; ++i) {
        int newChaserRdfId = 0;
        if (!FRONTEND_UpsertSelfCmd(battle, 0, &newChaserRdfId)) {
            ok = false;
            break;
        }
        FRONTEND_Step(battle);
        auto* rdf = battle->rdfBuffer.GetByFrameId(battle->timerRdfId);
        if (nullptr == rdf || 0 >= rdf->dynamic_trap_count()) {
            ok = false;
            break;
        }
        const auto& tp = rdf->dynamic_traps(0);
        const float dx = tp.x() - centerX;
        const float dy = tp.y() - centerY;
        const float dz = tp.z() - centerZ;
        const float r = std::sqrt(dx * dx + dy * dy + dz * dz);
        const float speed = std::sqrt(tp.vel_x() * tp.vel_x() + tp.vel_y() * tp.vel_y() + tp.vel_z() * tp.vel_z());
        maxRadiusErr = std::max(maxRadiusErr, std::fabs(r - radius));
        maxSpeedErr = std::max(maxSpeedErr, std::fabs(speed - expectedSpeed));
        maxSpinErr = std::max(maxSpinErr, std::fabs(tp.ang_vel_x() - spinSpeed));
        maxAbsZDiff = std::max(maxAbsZDiff, std::fabs(dz));
        if (2 <= i) {
            if (std::fabs(r - radius) > 2.0f || std::fabs(speed - expectedSpeed) > 2.0f) ok = false;
            if (std::fabs(tp.ang_vel_x() - spinSpeed) > 0.5f) ok = false;
            if (TrapState::TpWalking != tp.trap_state()) ok = false;
        }
        if (prevFrames >= 0 && tp.frames_in_trap_state() < prevFrames) ok = false;
        prevFrames = tp.frames_in_trap_state();
    }
    if (prevFrames <= 0 || maxAbsZDiff <= 1.0f) ok = false;
    std::cout << "TestCase77/rigid: radiusErr=" << maxRadiusErr << ", speedErr=" << maxSpeedErr << ", spinErr=" << maxSpinErr << ", maxAbsZDiff=" << maxAbsZDiff << std::endl;
    return ok;
}

static bool probeRigidSpinLinear(FrontendBattle* battle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto* startRdf = mockSliderTrapTestStartRdf1(theAllocator);
    auto* startTrap = startRdf->mutable_dynamic_traps(0);
    startTrap->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    const float startX = 0.0f, startY = 1500.0f, startZ = 100.0f;
    const float linearSpeed = 1.0f, spinSpeed = 2.0f;
    auto* cfg = initializerMapData->add_trap_config_from_tile_list();
    cfg->set_id(startTrap->id());
    cfg->set_tpt(startTrap->tpt());
    cfg->set_box_half_size_x(16.0f);
    cfg->set_box_half_size_y(16.0f);
    cfg->set_init_x(startX);
    cfg->set_init_y(startY);
    cfg->set_init_z(startZ);
    cfg->set_init_q_x(0.0f);
    cfg->set_init_q_y(0.0f);
    cfg->set_init_q_z(0.0f);
    cfg->set_init_q_w(1.0f);
    cfg->set_init_linear_vel_x(linearSpeed);
    cfg->set_init_spin_ang_vel_x(spinSpeed);
    cfg->set_linear_limit_1(-100.0f);
    cfg->set_linear_limit_2(100.0f);

    battle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    bool ok = true;
    float maxVelErr = 0.0f, maxSpinErr = 0.0f, maxQDiff = 0.0f;
    float lastX = 0.0f, lastQx = 0.0f, lastQw = 1.0f, lastVelX = 0.0f, lastAngX = 0.0f;
    for (int i = 0; i < 120; ++i) {
        int newChaserRdfId = 0;
        if (!FRONTEND_UpsertSelfCmd(battle, 0, &newChaserRdfId)) {
            ok = false;
            break;
        }
        FRONTEND_Step(battle);
        auto* rdf = battle->rdfBuffer.GetByFrameId(battle->timerRdfId);
        if (nullptr == rdf || 0 >= rdf->dynamic_trap_count()) {
            ok = false;
            break;
        }
        const auto& tp = rdf->dynamic_traps(0);
        lastX = tp.x();
        lastQx = tp.q_x();
        lastQw = tp.q_w();
        lastVelX = tp.vel_x();
        lastAngX = tp.ang_vel_x();
        maxVelErr = std::max(maxVelErr, std::fabs(tp.vel_x() - linearSpeed));
        maxSpinErr = std::max(maxSpinErr, std::fabs(tp.ang_vel_x() - spinSpeed));
        maxQDiff = std::max(maxQDiff, std::fabs(tp.q_x()) + std::fabs(tp.q_y()) + std::fabs(tp.q_z()) + std::fabs(tp.q_w() - 1.0f));
        if (2 <= i) {
            if (std::fabs(tp.vel_x() - linearSpeed) > 0.1f || std::fabs(tp.ang_vel_x() - spinSpeed) > 0.5f) ok = false;
            if (TrapState::TpWalking != tp.trap_state()) ok = false;
        }
    }
    if (maxQDiff <= 0.01f) ok = false;
    const int targetRdfId = battle->timerRdfId;
    battle->chaserRdfId = std::max(1, targetRdfId - 90);
    battle->chaserRdfIdLowerBound = battle->chaserRdfId;
    int newChaserRdfId = 0;
    if (!FRONTEND_ChaseRolledBackRdfs(battle, &newChaserRdfId, true)) ok = false;
    auto* rolledRdf = battle->rdfBuffer.GetByFrameId(targetRdfId);
    float rollbackDiff = 0.0f;
    if (nullptr == rolledRdf || 0 >= rolledRdf->dynamic_trap_count()) {
        ok = false;
    } else {
        const auto& tp = rolledRdf->dynamic_traps(0);
        rollbackDiff = std::fabs(tp.x() - lastX) + std::fabs(tp.q_x() - lastQx) + std::fabs(tp.q_w() - lastQw) + std::fabs(tp.vel_x() - lastVelX) + std::fabs(tp.ang_vel_x() - lastAngX);
        if (rollbackDiff > 1.0e-2f) ok = false;
    }
    std::cout << "TestCase77/rigidSpinLinear: velErr=" << maxVelErr << ", spinErr=" << maxSpinErr << ", qDiff=" << maxQDiff << ", rollbackDiff=" << rollbackDiff << std::endl;
    return ok;
}

static bool probeRigidSpinLinearOrthogonal(FrontendBattle* battle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto* startRdf = mockSliderTrapTestStartRdf1(theAllocator);
    auto* startTrap = startRdf->mutable_dynamic_traps(0);
    startTrap->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    const float startX = 0.0f, startY = 1500.0f, startZ = 100.0f;
    const float linearSpeed = 1.0f, spinSpeed = 2.0f;
    auto* cfg = initializerMapData->add_trap_config_from_tile_list();
    cfg->set_id(startTrap->id());
    cfg->set_tpt(startTrap->tpt());
    cfg->set_box_half_size_x(16.0f);
    cfg->set_box_half_size_y(16.0f);
    cfg->set_init_x(startX);
    cfg->set_init_y(startY);
    cfg->set_init_z(startZ);
    cfg->set_init_q_x(0.0f);
    cfg->set_init_q_y(0.0f);
    cfg->set_init_q_z(0.0f);
    cfg->set_init_q_w(1.0f);
    cfg->set_init_linear_vel_x(linearSpeed);
    cfg->set_init_spin_ang_vel_z(spinSpeed);
    cfg->set_linear_limit_1(-100.0f);
    cfg->set_linear_limit_2(100.0f);

    battle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    bool ok = true;
    float maxVelErr = 0.0f, maxSpinErr = 0.0f, maxQDiff = 0.0f;
    float lastX = 0.0f, lastQz = 0.0f, lastQw = 1.0f, lastVelX = 0.0f, lastAngZ = 0.0f;
    for (int i = 0; i < 120; ++i) {
        int newChaserRdfId = 0;
        if (!FRONTEND_UpsertSelfCmd(battle, 0, &newChaserRdfId)) {
            ok = false;
            break;
        }
        FRONTEND_Step(battle);
        auto* rdf = battle->rdfBuffer.GetByFrameId(battle->timerRdfId);
        if (nullptr == rdf || 0 >= rdf->dynamic_trap_count()) {
            ok = false;
            break;
        }
        const auto& tp = rdf->dynamic_traps(0);
        lastX = tp.x();
        lastQz = tp.q_z();
        lastQw = tp.q_w();
        lastVelX = tp.vel_x();
        lastAngZ = tp.ang_vel_z();
        maxVelErr = std::max(maxVelErr, std::fabs(tp.vel_x() - linearSpeed));
        maxSpinErr = std::max(maxSpinErr, std::fabs(tp.ang_vel_z() - spinSpeed));
        maxQDiff = std::max(maxQDiff, std::fabs(tp.q_x()) + std::fabs(tp.q_y()) + std::fabs(tp.q_z()) + std::fabs(tp.q_w() - 1.0f));
        if (2 <= i) {
            if (std::fabs(tp.vel_x() - linearSpeed) > 0.1f || std::fabs(tp.ang_vel_z() - spinSpeed) > 0.5f) ok = false;
            if (TrapState::TpWalking != tp.trap_state()) ok = false;
        }
    }
    if (maxQDiff <= 0.01f) ok = false;
    const int targetRdfId = battle->timerRdfId;
    battle->chaserRdfId = std::max(1, targetRdfId - 90);
    battle->chaserRdfIdLowerBound = battle->chaserRdfId;
    int newChaserRdfId = 0;
    if (!FRONTEND_ChaseRolledBackRdfs(battle, &newChaserRdfId, true)) ok = false;
    auto* rolledRdf = battle->rdfBuffer.GetByFrameId(targetRdfId);
    float rollbackDiff = 0.0f;
    if (nullptr == rolledRdf || 0 >= rolledRdf->dynamic_trap_count()) {
        ok = false;
    } else {
        const auto& tp = rolledRdf->dynamic_traps(0);
        rollbackDiff = std::fabs(tp.x() - lastX) + std::fabs(tp.q_z() - lastQz) + std::fabs(tp.q_w() - lastQw) + std::fabs(tp.vel_x() - lastVelX) + std::fabs(tp.ang_vel_z() - lastAngZ);
        if (rollbackDiff > 1.0e-2f) ok = false;
    }
    std::cout << "TestCase77/rigidSpinLinearOrthogonal: velErr=" << maxVelErr << ", spinErr=" << maxSpinErr << ", qDiff=" << maxQDiff << ", rollbackDiff=" << rollbackDiff << std::endl;
    return ok;
}

static bool probeRigidSpinLinearSkew(FrontendBattle* battle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto* startRdf = mockSliderTrapTestStartRdf1(theAllocator);
    auto* startTrap = startRdf->mutable_dynamic_traps(0);
    startTrap->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    const float linearX = 0.6f, linearY = 0.8f, spinYZ = 1.41421356f;
    auto* cfg = initializerMapData->add_trap_config_from_tile_list();
    cfg->set_id(startTrap->id());
    cfg->set_tpt(startTrap->tpt());
    cfg->set_box_half_size_x(16.0f);
    cfg->set_box_half_size_y(16.0f);
    cfg->set_init_x(0.0f);
    cfg->set_init_y(1500.0f);
    cfg->set_init_z(100.0f);
    cfg->set_init_q_w(1.0f);
    cfg->set_init_linear_vel_x(linearX);
    cfg->set_init_linear_vel_y(linearY);
    cfg->set_init_spin_ang_vel_y(spinYZ);
    cfg->set_init_spin_ang_vel_z(spinYZ);
    cfg->set_linear_limit_1(-100.0f);
    cfg->set_linear_limit_2(100.0f);

    battle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    bool ok = true;
    float maxVelErr = 0.0f, maxSpinErr = 0.0f, maxQDiff = 0.0f;
    float lastX = 0.0f, lastY = 0.0f, lastQy = 0.0f, lastQz = 0.0f, lastQw = 1.0f;
    float lastVelX = 0.0f, lastVelY = 0.0f, lastAngY = 0.0f, lastAngZ = 0.0f;
    for (int i = 0; i < 120; ++i) {
        int newChaserRdfId = 0;
        if (!FRONTEND_UpsertSelfCmd(battle, 0, &newChaserRdfId)) {
            ok = false;
            break;
        }
        FRONTEND_Step(battle);
        auto* rdf = battle->rdfBuffer.GetByFrameId(battle->timerRdfId);
        if (nullptr == rdf || 0 >= rdf->dynamic_trap_count()) {
            ok = false;
            break;
        }
        const auto& tp = rdf->dynamic_traps(0);
        lastX = tp.x();
        lastY = tp.y();
        lastQy = tp.q_y();
        lastQz = tp.q_z();
        lastQw = tp.q_w();
        lastVelX = tp.vel_x();
        lastVelY = tp.vel_y();
        lastAngY = tp.ang_vel_y();
        lastAngZ = tp.ang_vel_z();
        maxVelErr = std::max(maxVelErr, std::fabs(tp.vel_x() - linearX) + std::fabs(tp.vel_y() - linearY));
        maxSpinErr = std::max(maxSpinErr, std::fabs(tp.ang_vel_y() - spinYZ) + std::fabs(tp.ang_vel_z() - spinYZ));
        maxQDiff = std::max(maxQDiff, std::fabs(tp.q_x()) + std::fabs(tp.q_y()) + std::fabs(tp.q_z()) + std::fabs(tp.q_w() - 1.0f));
        if (2 <= i) {
            if (maxVelErr > 0.1f || maxSpinErr > 0.5f) ok = false;
            if (TrapState::TpWalking != tp.trap_state()) ok = false;
        }
    }
    if (maxQDiff <= 0.01f) ok = false;
    const int targetRdfId = battle->timerRdfId;
    battle->chaserRdfId = std::max(1, targetRdfId - 90);
    battle->chaserRdfIdLowerBound = battle->chaserRdfId;
    int newChaserRdfId = 0;
    if (!FRONTEND_ChaseRolledBackRdfs(battle, &newChaserRdfId, true)) ok = false;
    auto* rolledRdf = battle->rdfBuffer.GetByFrameId(targetRdfId);
    float rollbackDiff = 0.0f;
    if (nullptr == rolledRdf || 0 >= rolledRdf->dynamic_trap_count()) {
        ok = false;
    } else {
        const auto& tp = rolledRdf->dynamic_traps(0);
        rollbackDiff = std::fabs(tp.x() - lastX) + std::fabs(tp.y() - lastY) + std::fabs(tp.q_y() - lastQy) + std::fabs(tp.q_z() - lastQz) + std::fabs(tp.q_w() - lastQw) + std::fabs(tp.vel_x() - lastVelX) + std::fabs(tp.vel_y() - lastVelY) + std::fabs(tp.ang_vel_y() - lastAngY) + std::fabs(tp.ang_vel_z() - lastAngZ);
        if (rollbackDiff > 1.0e-2f) ok = false;
    }
    std::cout << "TestCase77/rigidSpinLinearSkew: velErr=" << maxVelErr << ", spinErr=" << maxSpinErr << ", qDiff=" << maxQDiff << ", rollbackDiff=" << rollbackDiff << std::endl;
    return ok;
}

static bool probeRigidLinearOnly(FrontendBattle* battle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto* startRdf = mockSliderTrapTestStartRdf1(theAllocator);
    auto* startTrap = startRdf->mutable_dynamic_traps(0);
    startTrap->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    const float linearSpeed = 1.0f;
    auto* cfg = initializerMapData->add_trap_config_from_tile_list();
    cfg->set_id(startTrap->id());
    cfg->set_tpt(startTrap->tpt());
    cfg->set_box_half_size_x(16.0f);
    cfg->set_box_half_size_y(16.0f);
    cfg->set_init_x(0.0f);
    cfg->set_init_y(1500.0f);
    cfg->set_init_z(100.0f);
    cfg->set_init_q_w(1.0f);
    cfg->set_init_linear_vel_x(linearSpeed);
    cfg->set_linear_limit_1(-100.0f);
    cfg->set_linear_limit_2(100.0f);

    battle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    bool ok = true;
    float maxVelErr = 0.0f, maxAngSpeed = 0.0f, maxQDiff = 0.0f, maxX = 0.0f;
    for (int i = 0; i < 120; ++i) {
        int newChaserRdfId = 0;
        if (!FRONTEND_UpsertSelfCmd(battle, 0, &newChaserRdfId)) {
            ok = false;
            break;
        }
        FRONTEND_Step(battle);
        auto* rdf = battle->rdfBuffer.GetByFrameId(battle->timerRdfId);
        if (nullptr == rdf || 0 >= rdf->dynamic_trap_count()) {
            ok = false;
            break;
        }
        const auto& tp = rdf->dynamic_traps(0);
        maxVelErr = std::max(maxVelErr, std::fabs(tp.vel_x() - linearSpeed));
        maxAngSpeed = std::max(maxAngSpeed, std::sqrt(tp.ang_vel_x() * tp.ang_vel_x() + tp.ang_vel_y() * tp.ang_vel_y() + tp.ang_vel_z() * tp.ang_vel_z()));
        maxQDiff = std::max(maxQDiff, std::fabs(tp.q_x()) + std::fabs(tp.q_y()) + std::fabs(tp.q_z()) + std::fabs(tp.q_w() - 1.0f));
        maxX = std::max(maxX, tp.x());
        if (2 <= i) {
            if (std::fabs(tp.vel_x() - linearSpeed) > 0.1f || maxAngSpeed > 0.01f) ok = false;
            if (TrapState::TpWalking != tp.trap_state()) ok = false;
        }
    }
    if (maxX < 0.5f || maxQDiff > 0.01f) ok = false;
    std::cout << "TestCase77/rigidLinearOnly: velErr=" << maxVelErr << ", maxAngSpeed=" << maxAngSpeed << ", qDiff=" << maxQDiff << ", maxX=" << maxX << std::endl;
    return ok;
}

static bool probeRigidSpinOnly(FrontendBattle* battle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto* startRdf = mockSliderTrapTestStartRdf1(theAllocator);
    auto* startTrap = startRdf->mutable_dynamic_traps(0);
    startTrap->set_tpt(globalPrimitiveConsts->tpts().rigid_toy());
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    const float spinSpeed = 2.0f;
    auto* cfg = initializerMapData->add_trap_config_from_tile_list();
    cfg->set_id(startTrap->id());
    cfg->set_tpt(startTrap->tpt());
    cfg->set_box_half_size_x(16.0f);
    cfg->set_box_half_size_y(16.0f);
    cfg->set_init_x(0.0f);
    cfg->set_init_y(1500.0f);
    cfg->set_init_z(100.0f);
    cfg->set_init_q_w(1.0f);
    cfg->set_init_spin_ang_vel_x(spinSpeed);

    battle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    bool ok = true;
    float maxPosDiff = 0.0f, maxSpinErr = 0.0f, maxQDiff = 0.0f;
    for (int i = 0; i < 120; ++i) {
        int newChaserRdfId = 0;
        if (!FRONTEND_UpsertSelfCmd(battle, 0, &newChaserRdfId)) {
            ok = false;
            break;
        }
        FRONTEND_Step(battle);
        auto* rdf = battle->rdfBuffer.GetByFrameId(battle->timerRdfId);
        if (nullptr == rdf || 0 >= rdf->dynamic_trap_count()) {
            ok = false;
            break;
        }
        const auto& tp = rdf->dynamic_traps(0);
        maxPosDiff = std::max(maxPosDiff, std::fabs(tp.x()) + std::fabs(tp.y() - 1500.0f) + std::fabs(tp.z() - 100.0f));
        maxSpinErr = std::max(maxSpinErr, std::fabs(tp.ang_vel_x() - spinSpeed));
        maxQDiff = std::max(maxQDiff, std::fabs(tp.q_x()) + std::fabs(tp.q_y()) + std::fabs(tp.q_z()) + std::fabs(tp.q_w() - 1.0f));
        if (2 <= i) {
            if (maxPosDiff > 0.01f || std::fabs(tp.ang_vel_x() - spinSpeed) > 0.5f) ok = false;
            if (TrapState::TpWalking != tp.trap_state()) ok = false;
        }
    }
    if (maxQDiff <= 0.01f) ok = false;
    std::cout << "TestCase77/rigidSpinOnly: posDiff=" << maxPosDiff << ", spinErr=" << maxSpinErr << ", qDiff=" << maxQDiff << std::endl;
    return ok;
}

bool runTestCase77(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, std::vector<std::vector<float>>& wideMapHulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    float radiusErr1 = 0, speedErr1 = 0, radiusErr2 = 0, speedErr2 = 0;
    bool ok1 = probeRigidPrecessionScenario(reusedBattle, hulls, inSingleJoinIndex, theAllocator, radiusErr1, speedErr1);
    theAllocator->Reset();
    reusedBattle->Clear();
    bool ok2 = probeRigidPrecessionScenario(reusedBattle, hulls, inSingleJoinIndex, theAllocator, radiusErr2, speedErr2);
    theAllocator->Reset();
    reusedBattle->Clear();
    bool ok3 = probeFerrisWheelTriggerReversal(reusedBattle, wideMapHulls, inSingleJoinIndex, theAllocator, true);
    theAllocator->Reset();
    reusedBattle->Clear();
    bool ok4 = probeRigidSpinPrecession(reusedBattle, hulls, inSingleJoinIndex, theAllocator);
    theAllocator->Reset();
    reusedBattle->Clear();
    bool ok5 = probeRigidSpinLinear(reusedBattle, hulls, inSingleJoinIndex, theAllocator);
    theAllocator->Reset();
    reusedBattle->Clear();
    bool ok6 = probeRigidLinearOnly(reusedBattle, hulls, inSingleJoinIndex, theAllocator);
    theAllocator->Reset();
    reusedBattle->Clear();
    bool ok7 = probeRigidSpinOnly(reusedBattle, hulls, inSingleJoinIndex, theAllocator);
    theAllocator->Reset();
    reusedBattle->Clear();
    bool ok8 = probeRigidSpinLinearOrthogonal(reusedBattle, hulls, inSingleJoinIndex, theAllocator);
    theAllocator->Reset();
    reusedBattle->Clear();
    bool ok9 = probeRigidSpinLinearSkew(reusedBattle, hulls, inSingleJoinIndex, theAllocator);
    theAllocator->Reset();
    reusedBattle->Clear();
    std::cout << "TestCase77/rigidPrecession: run1(radiusErr=" << radiusErr1 << ", speedErr=" << speedErr1
              << "), run2(radiusErr=" << radiusErr2 << ", speedErr=" << speedErr2 << "), triggerReversal=" << (ok3 ? "yes" : "no")
              << ", rigidSpinPrecession=" << (ok4 ? "yes" : "no") << ", rigidSpinLinear=" << (ok5 ? "yes" : "no")
              << ", rigidLinearOnly=" << (ok6 ? "yes" : "no") << ", rigidSpinOnly=" << (ok7 ? "yes" : "no")
              << ", rigidSpinLinearOrthogonal=" << (ok8 ? "yes" : "no") << ", rigidSpinLinearSkew=" << (ok9 ? "yes" : "no") << std::endl;
    if (!ok1 || !ok2 || !ok3 || !ok4 || !ok5 || !ok6 || !ok7 || !ok8 || !ok9) {
        std::cerr << "Failed TestCase77: Rigid trap motion combination invariants failed" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase77: Rigid trap precession and linear/spin combinations preserve their invariants\n" << std::endl;
    return true;
}

/*
[OMIT_SOFT_PUSHBACK] Scoped to FIRE_BAT1_TEST_WITH_VISION, the species that declares both the unconditional
"CharacterConfig.omit_soft_pushback" trait and 0 < "DodgedFramesInvincible": the trait must let characters pass through
with a zero "CharacterDownsync.frames_to_omit_soft_pushback" countdown, and the dodge must still fire.
The existing dodge regressions (TestCase56, TestCase61) cover the other dodge-capable species.
*/
RenderFrame* mockDodgeAnnihilateStartRdf(const bool inDodgingState, google::protobuf::Arena* theAllocator);

static bool probeConfigOmitSoftPushbackPassThrough(std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* arena, int* outCrossRdfId, float* outMinGap, int32_t* outMaxFosp, int32_t* outMaxFri) {
    *outCrossRdfId = -1;
    *outMinGap = 1.0e9f;
    *outMaxFosp = 0;
    *outMaxFri = 0;

    auto chSpecies = globalPrimitiveConsts->ch_species();
    const uint32_t npcSpecies = chSpecies.firebat1_test_with_vision();
    auto characterConfigs = globalConfigConsts->character_configs();
    const auto npcCc = characterConfigs[npcSpecies];

    FrontendBattle* battle = static_cast<FrontendBattle*>(FRONTEND_CreateBattle(512, true));
    WsReq* req = google::protobuf::Arena::Create<WsReq>(arena);
    RenderFrame* startRdf = mockBlackShooterTestStartRdf(arena);
    startRdf->mutable_npcs(0)->set_goal_as_npc(NpcGoal::NIdle);
    auto* npcChd = startRdf->mutable_npcs(0)->mutable_chd();
    npcChd->set_species_id(npcSpecies);
    npcChd->set_hp(npcCc.hp());
    npcChd->set_speed(npcCc.speed());
    npcChd->set_frames_invincible(0);
    npcChd->set_frames_to_omit_soft_pushback(0);
    npcChd->set_x(400);
    npcChd->set_y(100);
    TestHelper::AddHullsToWsReq(req, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    req->set_allocated_self_parsed_rdf(startRdf);
    battle->ResetStartRdf(req, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    const int startingRdfId = globalPrimitiveConsts->starting_render_frame_id();
    int newChaserRdfId = 0;
    for (int rdfId = startingRdfId; rdfId < startingRdfId + 120; rdfId++) {
        uint64_t inSingleInput = (startingRdfId + 20 <= rdfId) ? 3u : 0u; // hold "right"
        FRONTEND_UpsertSelfCmd(battle, inSingleInput, &newChaserRdfId);
        FRONTEND_Step(battle);

        auto* rdf = battle->rdfBuffer.GetByFrameId(rdfId);
        if (nullptr == rdf || 0 >= rdf->players_size() || 0 >= rdf->npc_count()) break;
        const CharacterDownsync& p1Chd = rdf->players(0).chd();
        const CharacterDownsync& npcChdNow = rdf->npcs(0).chd();
        *outMaxFosp = std::max(*outMaxFosp, p1Chd.frames_to_omit_soft_pushback());
        *outMaxFri = std::max(*outMaxFri, p1Chd.frames_invincible());
        float gap = npcChdNow.x() - p1Chd.x();
        if (p1Chd.x() > 340.f && gap < *outMinGap) *outMinGap = gap;
        if (0 > *outCrossRdfId && p1Chd.x() > npcChdNow.x() + 20.f) *outCrossRdfId = rdfId;
    }

    arena->Reset();
    battle->Clear();
    APP_DestroyBattle(battle);
    return (0 <= *outCrossRdfId) && (0.f > *outMinGap);
}

static bool probeConfigOmitStillDodges(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* arena, std::string& outDetail) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const uint32_t playerSpecies = chSpecies.firebat1_test_with_vision();
    auto characterConfigs = globalConfigConsts->character_configs();
    const auto cc = characterConfigs[playerSpecies];
    const int expectedDodgeRdfCnt = cc.dodged_frames_invincible();

    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(arena);
    auto* startRdf = mockDodgeAnnihilateStartRdf(true, arena);
    auto* p1Chd = startRdf->mutable_players(0)->mutable_chd();
    p1Chd->set_species_id(playerSpecies);
    p1Chd->set_hp(cc.hp());
    p1Chd->set_speed(cc.speed());
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    const int startingRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int loopRdfCnt = startingRdfId + 12;
    int newChaserRdfId = 0;
    int32_t maxFri = 0, maxFosp = 0;
    int32_t minHp = cc.hp();
    bool sawAtked1 = false;
    bool ok = true;
    for (int outerTimerRdfId = startingRdfId; outerTimerRdfId < loopRdfCnt; ++outerTimerRdfId) {
        if (!FRONTEND_UpsertSelfCmd(reusedBattle, 0, &newChaserRdfId)) { ok = false; break; }
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);
        auto* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        if (nullptr == outerTimerRdf || 0 >= outerTimerRdf->players_size()) { ok = false; break; }
        const auto& chd = outerTimerRdf->players(0).chd();
        maxFri = std::max(maxFri, chd.frames_invincible());
        maxFosp = std::max(maxFosp, chd.frames_to_omit_soft_pushback());
        minHp = std::min(minHp, chd.hp());
        if (CharacterState::Atked1 == chd.ch_state()) sawAtked1 = true;
    }

    std::ostringstream oss;
    oss << "expectedDodgeRdfCnt=" << expectedDodgeRdfCnt << ", maxFri=" << maxFri << ", maxFosp=" << maxFosp
        << ", minHp=" << minHp << "/" << cc.hp() << ", sawAtked1=" << (sawAtked1 ? "yes" : "no");
    outDetail = oss.str();

    if (0 >= expectedDodgeRdfCnt) ok = false;
    if (maxFri != expectedDodgeRdfCnt) ok = false;
    if (maxFosp != expectedDodgeRdfCnt) ok = false;
    if (minHp != cc.hp()) ok = false;
    if (sawAtked1) ok = false;

    arena->Reset();
    reusedBattle->Clear();
    return ok;
}

bool runTestCase78(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, std::vector<std::vector<float>>& wideMapHulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    bool ok = true;
    auto check = [&ok](const bool cond, const char* what) {
        if (!cond) {
            std::cerr << "TestCase78/FAILED: " << what << std::endl;
            ok = false;
        }
    };

    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto characterConfigs = globalConfigConsts->character_configs();
    const auto firebat1TestCc = characterConfigs[chSpecies.firebat1_test_with_vision()];
    check(firebat1TestCc.omit_soft_pushback() && 0 < firebat1TestCc.dodged_frames_invincible(), "FIRE_BAT1_TEST_WITH_VISION: omit_soft_pushback == true and dodged_frames_invincible > 0");

    int crossRdfId = -1;
    float minGap = 1.0e9f;
    int32_t maxFosp = 0, maxFri = 0;
    probeConfigOmitSoftPushbackPassThrough(wideMapHulls, inSingleJoinIndex, theAllocator, &crossRdfId, &minGap, &maxFosp, &maxFri);
    check(0 <= crossRdfId, "FIRE_BAT1_TEST_WITH_VISION must let the player pass through with frames_to_omit_soft_pushback == 0 on both sides");
    check(0.f > minGap, "the crossing must overlap the FIRE_BAT1_TEST_WITH_VISION body (gap < 0)");
    check(0 == maxFosp && 0 == maxFri, "the pass-through must not involve any frames_to_omit_soft_pushback / frames_invincible countdown");
    std::cout << "TestCase78/staticOmit: crossRdf=" << crossRdfId << ", minGap=" << minGap << ", maxFosp=" << maxFosp << ", maxFri=" << maxFri << std::endl;

    std::string dodgeDetail;
    const bool dodgeOk = probeConfigOmitStillDodges(reusedBattle, hulls, inSingleJoinIndex, theAllocator, dodgeDetail);
    check(dodgeOk, "FIRE_BAT1_TEST_WITH_VISION (omit_soft_pushback == true, dodged_frames_invincible > 0) must still dodge an Active bullet hit during Sliding");
    std::cout << "TestCase78/dodgeWithOmit: " << dodgeDetail << std::endl;

    if (!ok) {
        std::cerr << "Failed TestCase78: omit_soft_pushback is not orthogonal to dodge" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase78: FIRE_BAT1_TEST_WITH_VISION always omits soft pushback (zero countdown) while 0 < dodged_frames_invincible still dodges" << std::endl << std::endl;
    return true;
}

/*
[ZERO_DODGE_CONFIG] With "dodged_frames_invincible == 0", a slide's BulletConfig still grants its own startup
i-frames and its Skill recovery still arms omit-soft-pushback. Once those i-frames expire, a hostile bullet must
land as damage instead of becoming a zero-frame dodge or extending the slide's configured countdowns.
TestCase56 covers the same timeline with the original positive "dodged_frames_invincible".
*/
bool runTestCase79(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, const int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    const uint32_t hunterSlidingId = 134; // PbPrimitives.HunterSlidingId
    const auto chSpecies = globalPrimitiveConsts->ch_species();
    const uint32_t hunterSpecies = chSpecies.bountyhunter();
    auto* mutableConfigs = const_cast<ConfigConsts*>(globalConfigConsts);
    auto& characterConfigs = *mutableConfigs->mutable_character_configs();
    auto& skillConfigs = *mutableConfigs->mutable_skill_configs();
    CharacterConfig* hunterCcPtr = nullptr;
    for (auto& kv : characterConfigs) {
        if (hunterSpecies == kv.first) {
            hunterCcPtr = &kv.second;
            break;
        }
    }
    Skill* slidingSkillPtr = nullptr;
    for (auto& kv : skillConfigs) {
        if (hunterSlidingId == kv.first) {
            slidingSkillPtr = &kv.second;
            break;
        }
    }
    if (nullptr == hunterCcPtr || nullptr == slidingSkillPtr || 0 >= slidingSkillPtr->hits_size()) {
        std::cerr << "Failed TestCase79: missing BOUNTY_HUNTER config or HunterSliding hit config" << std::endl;
        exit(1);
    }

    CharacterConfig& hunterCc = *hunterCcPtr;
    Skill& slidingSkill = *slidingSkillPtr;
    BulletConfig& slidingHit = *slidingSkill.mutable_hits(0);
    const int oldDodgedFramesInvincible = hunterCc.dodged_frames_invincible();
    const int oldStartupInvincibleFrames = slidingHit.startup_invincible_frames();
    const bool oldOmitSoftPushback = slidingHit.omit_soft_pushback();
    const int configuredStartupInvincibleFrames = 3;
    const int configuredRecoveryFrames = slidingSkill.recovery_frames();
    bool ok = (oldDodgedFramesInvincible > 0 && configuredStartupInvincibleFrames > 0 && configuredRecoveryFrames > configuredStartupInvincibleFrames);
    if (!ok) {
        std::cerr << "TestCase79/setup: expected oldDodgedFramesInvincible>0, configuredStartupInvincibleFrames>0 and recovery>startup, got "
                  << oldDodgedFramesInvincible << ", " << configuredStartupInvincibleFrames << ", " << configuredRecoveryFrames << std::endl;
    }

    hunterCc.set_dodged_frames_invincible(0);
    slidingHit.set_startup_invincible_frames(configuredStartupInvincibleFrames);
    slidingHit.set_omit_soft_pushback(true);

    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest28Data(initializerMapData, hulls, theAllocator);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    const int startRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int loopEndRdfId = startRdfId + 220;
    int newChaserRdfId = 0;
    int firstSlideRdfId = -1;
    int lastSlideRdfId = -1;
    int firstDamageRdfId = -1;
    int firstDamageHp = -1;
    int slideCastFramesInvincible = -1;
    int slideCastFramesToOmitSoftPushback = -1;
    int maxFramesInvincibleDuringSlide = 0;
    int maxFramesToOmitSoftPushbackDuringSlide = 0;
    int prevFramesInvincible = -1;
    int prevFramesToOmitSoftPushback = -1;
    int framesInvincibleBeforeDamage = -1;
    int framesToOmitSoftPushbackBeforeDamage = -1;
    bool framesDeviatedFromNormalCountdown = false;
    bool sawSliding = false;

    for (int outerTimerRdfId = startRdfId; outerTimerRdfId < loopEndRdfId; ++outerTimerRdfId) {
        const uint64_t inSingleInput = getSelfCmdByRdfId(testCmds56, outerTimerRdfId);
        if (!FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId)) {
            std::cerr << "TestCase79: failed to inject cmd at rdf=" << outerTimerRdfId << std::endl;
            ok = false;
            break;
        }
        FRONTEND_Step(reusedBattle);
        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        if (nullptr == outerTimerRdf || 0 >= outerTimerRdf->players_size()) {
            std::cerr << "TestCase79: missing stepped rdf at rdf=" << outerTimerRdfId << std::endl;
            ok = false;
            break;
        }
        const CharacterDownsync& chd = outerTimerRdf->players(0).chd();
        if (0 > firstDamageRdfId && chd.hp() < hunterCc.hp()) {
            firstDamageRdfId = outerTimerRdfId;
            firstDamageHp = chd.hp();
            framesInvincibleBeforeDamage = prevFramesInvincible;
            framesToOmitSoftPushbackBeforeDamage = prevFramesToOmitSoftPushback;
        }
        if (CharacterState::Sliding == chd.ch_state()) {
            sawSliding = true;
            if (0 > firstSlideRdfId) {
                firstSlideRdfId = outerTimerRdfId;
                slideCastFramesInvincible = chd.frames_invincible();
                slideCastFramesToOmitSoftPushback = chd.frames_to_omit_soft_pushback();
            }
            lastSlideRdfId = outerTimerRdfId;
            maxFramesInvincibleDuringSlide = std::max(maxFramesInvincibleDuringSlide, chd.frames_invincible());
            maxFramesToOmitSoftPushbackDuringSlide = std::max(maxFramesToOmitSoftPushbackDuringSlide, chd.frames_to_omit_soft_pushback());
            if (0 > firstDamageRdfId) {
                if (outerTimerRdfId - firstSlideRdfId < configuredStartupInvincibleFrames) {
                    const int expectedFramesInvincible = configuredStartupInvincibleFrames - (outerTimerRdfId - firstSlideRdfId);
                    if (chd.frames_invincible() != expectedFramesInvincible) framesDeviatedFromNormalCountdown = true;
                }
                if (outerTimerRdfId - firstSlideRdfId < configuredRecoveryFrames) {
                    const int expectedFramesToOmitSoftPushback = configuredRecoveryFrames - (outerTimerRdfId - firstSlideRdfId);
                    if (chd.frames_to_omit_soft_pushback() != expectedFramesToOmitSoftPushback) framesDeviatedFromNormalCountdown = true;
                }
            }
        }
        prevFramesInvincible = chd.frames_invincible();
        prevFramesToOmitSoftPushback = chd.frames_to_omit_soft_pushback();
    }

    if (0 == hunterCc.dodged_frames_invincible()) {
        std::cout << "TestCase79/config: dodged_frames_invincible=0, startup_invincible_frames=" << configuredStartupInvincibleFrames
                  << ", omit_soft_pushback=true, recovery_frames=" << configuredRecoveryFrames << std::endl;
    } else {
        ok = false;
    }
    if (sawSliding) {
        std::cout << "TestCase79/slide: slide=[" << firstSlideRdfId << ", " << lastSlideRdfId << "], cast fri=" << slideCastFramesInvincible
                  << ", cast fosp=" << slideCastFramesToOmitSoftPushback << ", max fri=" << maxFramesInvincibleDuringSlide
                  << ", max fosp=" << maxFramesToOmitSoftPushbackDuringSlide << std::endl;
        if (configuredStartupInvincibleFrames != slideCastFramesInvincible || configuredRecoveryFrames != slideCastFramesToOmitSoftPushback) {
            std::cerr << "TestCase79: slide did not receive the frames configured on its BulletConfig/Skill" << std::endl;
            ok = false;
        }
        if (configuredStartupInvincibleFrames != maxFramesInvincibleDuringSlide || configuredRecoveryFrames != maxFramesToOmitSoftPushbackDuringSlide) {
            std::cerr << "TestCase79: a dodge extended or overwrote the slide's configured frame countdowns" << std::endl;
            ok = false;
        }
        if (framesDeviatedFromNormalCountdown) {
            std::cerr << "TestCase79: slide frame countdowns deviated from the configured values without a qualifying dodge grant" << std::endl;
            ok = false;
        }
    } else {
        std::cerr << "TestCase79: the test input never started Sliding" << std::endl;
        ok = false;
    }
    if (0 < firstDamageRdfId) {
        std::cout << "TestCase79/hit: first damage at rdf=" << firstDamageRdfId << ", prev fri=" << framesInvincibleBeforeDamage
                  << ", prev fosp=" << framesToOmitSoftPushbackBeforeDamage << ", hp=" << firstDamageHp << "/" << hunterCc.hp() << std::endl;
        if (0 != framesInvincibleBeforeDamage || 0 >= framesToOmitSoftPushbackBeforeDamage) {
            std::cerr << "TestCase79: damage did not land with slide i-frames expired but frames_to_omit_soft_pushback still active" << std::endl;
            ok = false;
        }
    } else {
        std::cerr << "TestCase79: expected the bullet to deal damage after the slide's configured i-frames expired; no damage observed" << std::endl;
        ok = false;
    }

    hunterCc.set_dodged_frames_invincible(oldDodgedFramesInvincible);
    slidingHit.set_startup_invincible_frames(oldStartupInvincibleFrames);
    slidingHit.set_omit_soft_pushback(oldOmitSoftPushback);
    theAllocator->Reset();
    reusedBattle->Clear();
    if (!ok) {
        std::cerr << "Failed TestCase79: dodged_frames_invincible=0 must disable auto-dodge without disturbing slide-configured frames" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase79: dodged_frames_invincible=0 keeps slide-configured i-frames/soft-pushback omission, then lets the hit land without a zero-frame dodge" << std::endl << std::endl;
    return true;
}

bool runTestCase80(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, const int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* firstInitializer = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest28Data(firstInitializer, hulls, theAllocator);
    reusedBattle->ResetStartRdf(firstInitializer, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    const int startRdfId = reusedBattle->rdfBuffer.GetLast()->id();
    StepResult* firstResult = reusedBattle->stepResultBuffer.GetByFrameId(startRdfId);
    if (nullptr == firstResult) {
        std::cerr << "Failed TestCase80: missing start StepResult before battle reuse" << std::endl;
        exit(1);
    }
    firstResult->set_aiming_ray_count(1);
    firstResult->set_fulfilled_triggers_cnt(1);
    firstResult->set_prepared_trigger_uds_cnt(1);
    StepResult* staleCell = firstResult;
    const int stepResultCapacity = reusedBattle->stepResultBuffer.N;
    for (int i = 0; i < stepResultCapacity; ++i) {
        StepResult* retained = reusedBattle->stepResultBuffer.DryPut();
        retained->set_aiming_ray_count(1);
        retained->set_fulfilled_triggers_cnt(1);
        retained->set_prepared_trigger_uds_cnt(1);
    }
    for (int i = 0; i < stepResultCapacity - 1; ++i) reusedBattle->stepResultBuffer.Pop();

    // Phase boundary order is mandatory: the allocator owns the request, the battle owns only semi-perm rows.
    theAllocator->Reset();
    reusedBattle->Clear();
    bool allRetainedCleared = true;
    for (int i = 0; i < stepResultCapacity; ++i) {
        StepResult* retained = reusedBattle->stepResultBuffer.Eles[i];
        if (nullptr == retained) continue;
        if (0 != retained->aiming_ray_count() || 0 != retained->fulfilled_triggers_cnt() || 0 != retained->prepared_trigger_uds_cnt()) {
            allRetainedCleared = false;
            break;
        }
    }

    WsReq* secondInitializer = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest28Data(secondInitializer, hulls, theAllocator);
    reusedBattle->ResetStartRdf(secondInitializer, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    StepResult* reusedResult = reusedBattle->stepResultBuffer.GetByFrameId(reusedBattle->rdfBuffer.GetLast()->id());
    const bool sameCell = (reusedResult == staleCell);
    const uint32_t aimingRayCnt = (nullptr == reusedResult ? UINT32_MAX : reusedResult->aiming_ray_count());
    const uint32_t fulfilledTriggerCnt = (nullptr == reusedResult ? UINT32_MAX : reusedResult->fulfilled_triggers_cnt());
    const uint32_t preparedTriggerCnt = (nullptr == reusedResult ? UINT32_MAX : reusedResult->prepared_trigger_uds_cnt());
    bool paddingCellsCleared = true;
    bool snapshotApplied = false;
    if (nullptr != reusedResult && 0 == aimingRayCnt && 0 == fulfilledTriggerCnt && 0 == preparedTriggerCnt) {
        for (int i = 0; i < stepResultCapacity; ++i) {
            StepResult* retained = reusedBattle->stepResultBuffer.Eles[i];
            if (nullptr == retained) continue;
            retained->set_aiming_ray_count(1);
            retained->set_fulfilled_triggers_cnt(1);
            retained->set_prepared_trigger_uds_cnt(1);
        }
        const int refRdfId = startRdfId + 2;
        // Keep this message off the test arena: its generated CopyFrom/destructor code is linked
        // into joltc.dll with static protobuf/CRT, while the test exe would free the arena blocks.
        DownsyncSnapshot snapshot;
        snapshot.set_ref_rdf_id(refRdfId);
        RenderFrame* refRdf = snapshot.mutable_ref_rdf();
        refRdf->CopyFrom(*reusedBattle->rdfBuffer.GetByFrameId(startRdfId));
        refRdf->set_id(refRdfId);
        int evicted = 0, delayedEvicted = 0, outChaser = 0, outLcac = 0, outUdpLcac = 0, outMaxFront = 0, outMinFront = 0;
        snapshotApplied = reusedBattle->OnDownsyncSnapshotReceived(&snapshot, &evicted, &delayedEvicted, &outChaser, &outLcac, &outUdpLcac, &outMaxFront, &outMinFront);
        StepResult* gapResult = reusedBattle->stepResultBuffer.GetByFrameId(startRdfId + 1);
        StepResult* targetResult = reusedBattle->stepResultBuffer.GetByFrameId(refRdfId);
        if (nullptr == gapResult || nullptr == targetResult
            || 0 != gapResult->aiming_ray_count() || 0 != gapResult->fulfilled_triggers_cnt() || 0 != gapResult->prepared_trigger_uds_cnt()
            || 0 != targetResult->aiming_ray_count() || 0 != targetResult->fulfilled_triggers_cnt() || 0 != targetResult->prepared_trigger_uds_cnt()) {
            paddingCellsCleared = false;
        }
    } else {
        paddingCellsCleared = false;
    }
    const bool ok = sameCell && nullptr != reusedResult && 0 == aimingRayCnt && 0 == fulfilledTriggerCnt && 0 == preparedTriggerCnt
        && allRetainedCleared && snapshotApplied && paddingCellsCleared;

    theAllocator->Reset();
    reusedBattle->Clear();
    std::cout << "TestCase80/sameCell=" << sameCell << ", aimingRayCnt=" << aimingRayCnt
              << ", fulfilledTriggerCnt=" << fulfilledTriggerCnt << ", preparedTriggerCnt=" << preparedTriggerCnt
              << ", allRetainedCleared=" << allRetainedCleared << ", snapshotApplied=" << snapshotApplied
              << ", paddingCellsCleared=" << paddingCellsCleared << std::endl;
    if (!ok) {
        std::cerr << "Failed TestCase80: reused battle exposed the previous battle's StepResult counts" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase80: persistent StepResult cells reset their counts across battle reuse" << std::endl << std::endl;
    return true;
}

static RenderFrame* mockAimingVisionTiltTestRdf(google::protobuf::Arena* theAllocator, const bool withTilt, const uint32_t npcSpeciesId) {
    RenderFrame* startRdf = mockAimingRayLatchTestRdf(theAllocator);
    auto* playerChd = startRdf->mutable_players(0)->mutable_chd();
    playerChd->set_x(60);
    playerChd->set_y(100);

    auto* npcChd = startRdf->mutable_npcs(0)->mutable_chd();
    const CharacterConfig* npcCc = findCharacterConfigLinear(npcSpeciesId);
    JPH_ASSERT(nullptr != npcCc);
    npcChd->set_species_id(npcSpeciesId);
    npcChd->set_hp(npcCc->hp());
    npcChd->set_mp(npcCc->mp());
    npcChd->set_speed(npcCc->speed());
    npcChd->set_x(-30);
    npcChd->set_y(190);
    npcChd->set_q_x(0);
    npcChd->set_q_y(0);
    npcChd->set_q_z(0);
    npcChd->set_q_w(1);

    const Quat aimQ = withTilt ? Quat::sRotation(Vec3::sAxisZ(), -0.25f * JPH_PI) : Quat::sIdentity();
    npcChd->set_aiming_q_x(aimQ.GetX());
    npcChd->set_aiming_q_y(aimQ.GetY());
    npcChd->set_aiming_q_z(aimQ.GetZ());
    npcChd->set_aiming_q_w(aimQ.GetW());
    return startRdf;
}

static bool runAimingVisionTiltScenario(std::vector<std::vector<float>>& hulls, const int inSingleJoinIndex, google::protobuf::Arena* theAllocator, const bool withTilt, const uint32_t npcSpeciesId) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    RenderFrame* startRdf = mockAimingVisionTiltTestRdf(theAllocator, withTilt, npcSpeciesId);
    const int startRdfId = startRdf->id();
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);

    FrontendBattle* battle = static_cast<FrontendBattle*>(FRONTEND_CreateBattle(512, true));
    battle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);
    int newChaserRdfId = 0;
    if (!FRONTEND_UpsertSelfCmd(battle, 0, &newChaserRdfId)) {
        std::cerr << "TestCase81/Failed to inject start cmd" << std::endl;
        exit(1);
    }
    FRONTEND_Step(battle);

    RenderFrame* nextRdf = battle->rdfBuffer.GetByFrameId(startRdfId + 1);
    const bool acquired = (nullptr != nextRdf && 0 != nextRdf->npcs(0).chd().locking_on_ud());

    theAllocator->Reset();
    APP_DestroyBattle(battle);
    return acquired;
}

bool runTestCase81(FrontendBattle* inUnusedReusedBattle, std::vector<std::vector<float>>& hulls, const int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    // BlackShooter1 uses the base reaction; BlackShooter2 overrides the post-step vision pass.
    const auto sh1Species = globalPrimitiveConsts->ch_species().blackshooter1();
    const auto sh2Species = globalPrimitiveConsts->ch_species().blackshooter2();
    const bool baseAcquiredWithTilt = runAimingVisionTiltScenario(hulls, inSingleJoinIndex, theAllocator, true, sh1Species);
    const bool baseAcquiredWithoutTilt = runAimingVisionTiltScenario(hulls, inSingleJoinIndex, theAllocator, false, sh1Species);
    const bool shooter2AcquiredWithTilt = runAimingVisionTiltScenario(hulls, inSingleJoinIndex, theAllocator, true, sh2Species);
    const bool shooter2AcquiredWithoutTilt = runAimingVisionTiltScenario(hulls, inSingleJoinIndex, theAllocator, false, sh2Species);
    std::cout << "TestCase81/baseTilt=" << baseAcquiredWithTilt
              << ", baseNoTilt=" << baseAcquiredWithoutTilt
              << ", blackShooter2Tilt=" << shooter2AcquiredWithTilt
              << ", blackShooter2NoTilt=" << shooter2AcquiredWithoutTilt << std::endl;
    if (!baseAcquiredWithTilt || baseAcquiredWithoutTilt || !shooter2AcquiredWithTilt || shooter2AcquiredWithoutTilt) {
        std::cerr << "Failed TestCase81: NPC vision volume does not follow aiming_q" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase81: NPC vision volume follows aiming_q" << std::endl << std::endl;
    return true;
}

// Earlier cases mutate shared native tables; this restores the baseline for later isolated scenarios.
void reloadNativeConfigBaseline() {
    std::ifstream primitiveConstsFin(executableFolder.string() + "/PrimitiveConsts.pb", std::ios::in | std::ios::binary);
    if (!primitiveConstsFin.is_open()) {
        std::cerr << "Failed to open PrimitiveConsts.pb" << std::endl;
        exit(1);
    }
    memset(pbByteBuffer, 0, sizeof(pbByteBuffer));
    primitiveConstsFin.read(pbByteBuffer, pbBufferSizeLimit);
    size_t bytesRead = primitiveConstsFin.gcount();
    PrimitiveConsts_Init(pbByteBuffer, bytesRead);

    std::ifstream configConstsFin(executableFolder.string() + "/ConfigConsts.pb", std::ios::in | std::ios::binary);
    if (!configConstsFin.is_open()) {
        std::cerr << "Failed to open ConfigConsts.pb" << std::endl;
        exit(1);
    }
    memset(pbByteBuffer, 0, sizeof(pbByteBuffer));
    configConstsFin.read(pbByteBuffer, pbBufferSizeLimit);
    bytesRead = configConstsFin.gcount();
    ConfigConsts_Init(pbByteBuffer, bytesRead);
}

int main(int argc, char** argv)
{
#ifndef NDEBUG
    std::cout << "Starting in debug mode" << std::endl;
#else
    std::cout << "Starting in release" << std::endl;
#endif
    path exePath(argv[0]);

    // Get the parent path (the directory containing the executable)
    executableFolder = exePath.parent_path();
    std::ifstream primitiveConstsFin(executableFolder.string() + "/PrimitiveConsts.pb", std::ios::in | std::ios::binary);
    if (!primitiveConstsFin.is_open()) {
        std::cerr << "Failed to open PrimitiveConsts.pb" << std::endl;
        exit(1);
    }
    memset(pbByteBuffer, 0, sizeof(pbByteBuffer));
    primitiveConstsFin.read(pbByteBuffer, pbBufferSizeLimit);
    size_t bytesRead = primitiveConstsFin.gcount(); // Get actual bytes read
    PrimitiveConsts_Init(pbByteBuffer, bytesRead);
    std::cout << "==== TestCase0 runs HERE (before any battle); LeakDetection runs after JPH_Shutdown at the very end ====" << std::endl;
    if (!runTestCase0(pbByteBuffer, (int)bytesRead)) {
        std::cerr << "Aborting: TestCase0 reported a leak" << std::endl;
        exit(1);
    }
    primitiveConstsFin.close();

    std::ifstream configConstsFin(executableFolder.string() + "/ConfigConsts.pb", std::ios::in | std::ios::binary);
    if (!configConstsFin.is_open()) {
        std::cerr << "Failed to open ConfigConsts.pb" << std::endl;
        exit(1);
    }
    memset(pbByteBuffer, 0, sizeof(pbByteBuffer));
    configConstsFin.read(pbByteBuffer, pbBufferSizeLimit);
    bytesRead = configConstsFin.gcount(); // Get actual bytes read
    ConfigConsts_Init(pbByteBuffer, bytesRead);
#ifndef NDEBUG
    auto skillConfigs = globalConfigConsts->skill_configs();
    std::ostringstream oss;
    oss << "skillConfig keys: [ ";
    for (const auto& pair : skillConfigs) {
        oss << pair.first << " ";
    }
    oss << "]";
    std::cout << oss.str() << std::endl;
#endif
    primitiveConstsFin.close();

    // Kindly note that "hull1" goes clockwise, and counter-clockwise DOESN'T WORK to support a character (i.e. OnContactAdded/OnContactPersisted)! However, using "JPH::CharacterVirtual" works and I don't know why yet...
    std::vector<float> hull1 = {
        -100, 0,
        -100, 100,
        100, 100,
        100, 0
    };

    std::vector<float> hull2 = {
        -200, 0,
        -200, 1000,
        -100, 1000,
        -100, 0
    };

    std::vector<float> hull3 = {
        100, 0,
        100, 1000,
        200, 1000,
        200, 0
    };

    std::vector<std::vector<float>> hulls = { hull1, hull2, hull3 };
    std::vector<std::vector<float>> fallenDeathHulls = { hull1, hull2 };

    std::vector<float> npcVisionHull1 = {
        // Lower floor
        -500, 0,
        -500, 100,
        500, 100,
        500, 0
    };

    std::vector<float> npcVisionHull2 = {
        // Left pillar
        -800, 0,
        -800, 1000,
        -500, 1000,
        -500, 0
    };

    std::vector<float> npcVisionHull3 = {
        // Right pillar
        500, 1000,
        800, 1000,
        800, 0,
        500, 0,
    };

    std::vector<float> npcVisionHull4 = {
        // Lower floor small platform
        -50, 0,
        -50, 140,
        +50, 140,
        +50, 0
    };

    std::vector<float> npcVisionHull5 = {
        // Upper floor, only a right wing is provided to hold npc2, intentionally overlapping with "npcVisionHull3" to test edge cases
        -200, 400,
        -200, 500,
        750, 500,
        750, 400
    };

    std::vector<float> npcVisionHull6 = {
        // Upper floor small platform that's jumpable, intentionally overlapping with "npcVisionHull7" to test edge cases
        -200, 500,
        -200, 520,
        300, 520,
        300, 500
    };

    std::vector<float> npcVisionHull7 = {
        // Upper floor small platform at its left edge that's not jumpable
        -200, 500,
        -200, 600,
        100, 600,
        100, 500
    };

    std::vector<std::vector<float>> npcVisionHulls = { npcVisionHull1, npcVisionHull2, npcVisionHull3, npcVisionHull4, npcVisionHull5, npcVisionHull6, npcVisionHull7 };

    std::vector<float> wideMapHull1 = {
        // Lower floor
        -500, 0,
        -500, 100,
        500, 100,
        500, 0
    };

    std::vector<float> wideMapHull2 = {
        // Left pillar
        -800, 0,
        -800, 1000,
        -500, 1000,
        -500, 0
    };

    std::vector<float> wideMapHull3 = {
        // Right pillar
        500, 1000,
        800, 1000,
        800, 0,
        500, 0,
    };

    std::vector<float> wideMapHull4 = {
        // Upper-Left pillar
        -300, 100,
        -300, 300,
        -320, 300,
        -320, 100
    };

    std::vector<std::vector<float>> wideMapHulls = { wideMapHull1, wideMapHull2, wideMapHull3, wideMapHull4 };

    std::vector<float> slipJumpHull1 = {
        -500, 0,
        -500, 100,
        500, 100,
        500, 0
    };

    std::vector<float> slipJumpHull2 = {
        -80, 150,
        -80, 166,
        -20, 166,
        -20, 150
    };

    std::vector<float> slipJumpHull3 = {
        -20, 150,
        -20, 166,
        +40, 166,
        +40, 150
    };

    std::vector<float> slipJumpHull4 = {
        +20, 150,
        +20, 166,
        +80, 166,
        +80, 150
    };

    std::vector<std::vector<float>> slipJumpMapHulls = { slipJumpHull1, slipJumpHull2, slipJumpHull3, slipJumpHull4 };

    std::vector<float> trapMapHull1 = {
        // Lower floor
        -500, 0,
        -500, 100,
        500, 100,
        500, 0
    };

    std::vector<float> trapMapHull2 = {
        // Left pillar
        -800, 0,
        -800, 1000,
        -500, 1000,
        -500, 0
    };

    std::vector<float> trapMapHull3 = {
        // Right pillar
        500, 1000,
        800, 1000,
        800, 0,
        500, 0,
    };

    std::vector<float> trapMapHull4 = {
        // Lower-right pillar
        300, 142,
        300, 206,
        480, 206,
        480, 142
    };

    std::vector<float> trapMapHull5 = {
        // Top Ceiling
        -500, 900,
        -500, 1000,
        500, 1000,
        500, 900
    };

    std::vector<std::vector<float>> trapMapHulls = { trapMapHull1, trapMapHull2, trapMapHull3, trapMapHull4, trapMapHull5 };

    std::vector<float> crouchMapHull1 = {
        // Right pillar
        1920, 528,
        2352, 528,
        2352, 0,
        1920, 0
    };

    std::vector<float> crouchMapHull2 = {
        // Left pillar
        224, 528,
        640, 528,
        640, 0,
        224, 0
    };

    std::vector<float> crouchMapHull3 = {
        // Top ceiling
        640, 528,
        1920, 528,
        1920, 512,
        640, 512,
    };

    std::vector<float> crouchMapHull4 = {
        // Crouch forcer
        832, 200,
        1088, 200,
        1088, 120,
        832, 120
    };

    std::vector<float> crouchMapHull5 = {
        // Floor
        528, 80,
        1920, 80,
        1920, 0,
        528, 0
    };
    
    std::vector<std::vector<float>> crouchMapHulls = {
       crouchMapHull1
       , crouchMapHull2
       , crouchMapHull3
       , crouchMapHull4
       , crouchMapHull5 };

    std::vector<float> flyingMapHull1 = {
        // Lower floor
        -500, 0,
        -500, 100,
        500, 100,
        500, 0
    };

    std::vector<float> flyingMapHull2 = {
        // Left pillar
        -800, 0,
        -800, 1000,
        -500, 1000,
        -500, 0
    };

    std::vector<float> flyingMapHull3 = {
        // Right pillar, intentionally made very thin to test edge case of vision detection
        500, 1000,
        516, 1000,
        516, 0,
        500, 0,
    };

    std::vector<float> flyingMapHull4 = {
        // Ceiling
        -500, 250,
        -500, 600,
        500, 600,
        500, 250
    };

    std::vector<std::vector<float>> flyingMapHulls = { flyingMapHull1, flyingMapHull2, flyingMapHull3, flyingMapHull4 };

    std::vector<float> stairsHull1 = {
        // floor
        -500, 0,
        -500, 100,
        500, 100,
        500, 0
    };

    std::vector<float> stairsHull2 = {
        // ceiling of regular barrier
        124, 200,
        124, 220,
        500, 220,
        500, 200
    };

    std::vector<float> stairsHull3 = {
        // ceiling of regular slip-jumpable
        -500, 200,
        -500, 220,
        -50, 220,
        -50, 200
    };

    std::vector<float> stairsHull4 = {
        // StairsN
        -50, 200,
        -50, 220,
        124, 220,
        124, 200
    };

    std::vector<float> stairsHull5 = {
        -100, 80,
        +0, 80,
        +140, 220,
        +40, 220
    };

    std::vector<std::vector<float>> stairsMapHulls = { stairsHull1, stairsHull2, stairsHull3, stairsHull4, stairsHull5 };

    std::vector<float> slopeHull1 = {
        // floor
        -1500, 0,
        -1500, 100,
        1500, 100,
        1500, 0
    };

    std::vector<float> slopeHull2 = {
        // left block adjacent to the slope
        -500, 100,
        -500, 220,
        -100, 220,
        -100, 100
    };

    std::vector<float> slopeHull3 = {
        // the slope towards left
        -100, 80,
        -100, 220,
        64, 220,
        300, 80
    };
    
    std::vector<float> slopeHull4 = {
        // right block adjacent to the slope
        752, 100,
        752, 220,
        1200, 220,
        1200, 100
    };

    std::vector<float> slopeHull5 = {
        // the slope towards right, and being a p-type stairs
        500, 80,
        736, 220,
        768, 220,
        532, 80
    };

    std::vector<std::vector<float>> slopeMapHulls = { slopeHull1, slopeHull2, slopeHull3, slopeHull4, slopeHull5 };


    std::vector<float> terrainSpikeHull1 = {
        -500, 0,
        -500, 100,
        500, 100,
        500, 0
    };

    std::vector<float> terrainSpikeHull2 = {
        -80, 100,
        -80, 120,
        -40, 120,
        -40, 100
    };

    std::vector<float> terrainSpikeHull3 = {
        -20, 150,
        -20, 166,
        +40, 166,
        +40, 150
    };

    std::vector<float> terrainSpikeHull4 = {
        +20, 150,
        +20, 166,
        +80, 166,
        +80, 150
    };

    std::vector<std::vector<float>> terrainSpikeMapHulls = { terrainSpikeHull1, terrainSpikeHull2, terrainSpikeHull3, terrainSpikeHull4 };

    JPH_Init(10*1024*1024);
    std::cout << "Initiated" << std::endl;
    
    RegisterDebugCallback(DebugLogCb);

    FrontendBattle* battle = static_cast<FrontendBattle*>(FRONTEND_CreateBattle(512, true));
    std::cout << "Created battle = " << battle << std::endl;

    int selfJoinIndex = 1;
    
    google::protobuf::Arena testCaseDataAllocator;
    google::protobuf::Arena* pbTestCaseDataAllocator = &testCaseDataAllocator;

    /*
    [WARNING] There's a "Windows static pb-arena (i.e. without Abseil DLL)" specific bug if "pbTestCaseDataAllocator->Reset()" is called AFTER "reusedBattle->Clear()" for around 20 times. 

    Hence I put "theAllocator->Reset()" BEFORE "reusedBattle->Clear()" in each "runTestCaseXxx(...)".
    */

    runTestCase1(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase2(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase3(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase4(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase5(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase6(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase7(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase8(battle, npcVisionHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase9(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase10(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase11(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase12(battle, fallenDeathHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase13(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase14(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase15(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase16(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase17(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase18(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase19(battle, slipJumpMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase20(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase21(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase22(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase23(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase24(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase25(battle, trapMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase26(battle, crouchMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase27(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase28(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase29(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase30(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase31(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase32(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase33(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase34(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase35(wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase36(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase37(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase38(battle, flyingMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase39(battle, stairsMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase40(battle, slopeMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase41(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase42(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase43(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase44(battle, terrainSpikeMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase45(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase46(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase47(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase48(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase49(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase50(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase51(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase52(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase53(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase54(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase55(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase56(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase57(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase58(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase59(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase60(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase61(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase62(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase63(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase64(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase65(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    /* "runTestCase66" runs on the shared battle and leaves the producer/release state on it for the following cases. */
    runTestCase66(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase67(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase68(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase69(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase70(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    /* Ordered after the ordinary shared-battle cases: a battle built from a shooter-bearing map perturbs the shared battle they reuse
    (reproducible with zero stepped rdf), so this case keeps its own battle and runs after all of them. */
    runTestCase71(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase72(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase73(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase74(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase75(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase76(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase77(battle, hulls, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase78(battle, hulls, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase79(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase80(battle, wideMapHulls, selfJoinIndex, pbTestCaseDataAllocator);
    runTestCase81(battle, hulls, selfJoinIndex, pbTestCaseDataAllocator);

    // clean up
    // [REMINDER] "startRdf" and "startRdf" will be automatically deallocated by the destructor of "wsReq"
    bool destroyRes = APP_DestroyBattle(battle);
    std::cout << "APP_DestroyBattle result=" << destroyRes << std::endl;
    JPH_Shutdown();
    if (!runLeakDetection()) {
        std::cerr << "Aborting: LeakDetection reported leftover DLL globals" << std::endl;
        return 1;
    }

	return 0;
}

#ifdef _WIN32
#include <windows.h>

int APIENTRY WinMain(HINSTANCE hInstance,
    HINSTANCE hPrevInstance,
    LPSTR lpCmdLine, int nCmdShow)
{
    return main(__argc, __argv);
}
#endif

uint32_t findMeleeBladeSkillId() {
    for (auto& [candSkillId, candSkill] : globalConfigConsts->skill_configs()) {
        if (1 <= candSkill.hits_size() && BulletType::Melee == candSkill.hits(0).b_type() && candSkill.hits(0).remains_upon_hit() && 10 == candSkill.hits(0).damage() && 12 == (int)candSkill.hits(0).hitbox_half_size_x()) {
            return candSkillId;
        }
    }
    std::cerr << "Couldn't find a 12x17 RemainsUponHit melee blade skill (Damage=10), is 'PbSkills.BasicBladeHit1' missing?" << std::endl;
    exit(1);
}

enum GolemVerdictScenario {
    GVS_ShieldArmOnly = 0,    // bullet box fully inside the SHIELD arm (x in [68,96], y in [201,249])
    GVS_CapsuleOnly = 1,      // bullet box fully inside the core capsule, clear of arm/head/legs
    GVS_CapsulePlusHead = 2,  // bullet box overlapping BOTH the capsule (hurtbox 80) and the head (hurtbox 100)
};

RenderFrame* mockGolemVerdictStartRdf(const GolemVerdictScenario scenario, google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(+0);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_w(1);

    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NIdle);
    auto npcCh1 = npc1->mutable_chd();
    auto golemSpecies = chSpecies.golem();
    auto golemCc = characterConfigs[golemSpecies];
    npcCh1->set_x(+0);
    npcCh1->set_y(100);
    npcCh1->set_speed(golemCc.speed());
    npcCh1->set_ch_state(CharacterState::Idle1);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_w(1); // facing +x so the shield arm sits at "joint_offset_x=82"
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_hp(golemCc.hp());
    npcCh1->set_species_id(golemSpecies);
    // Same team as the player: no hunting (see "runTestCase51"). The bullets are team 2, hence hostile to the Golem.
    npcCh1->set_bullet_team_id(1);

    float bulletX = 0, bulletY = 0;
    switch (scenario) {
    case GVS_ShieldArmOnly:   bulletX = 82.0f; bulletY = 225.0f; break;
    case GVS_CapsuleOnly:     bulletX = 0.0f;  bulletY = 250.0f; break;
    case GVS_CapsulePlusHead: bulletX = 0.0f;  bulletY = 318.0f; break;
    default: JPH_ASSERT(false);
    }

    auto bl1 = startRdf->mutable_bullets(0);
    bl1->set_id(bulletIdCounter++);
    bl1->set_skill_id(findHopperMissileDemoSkillId());
    bl1->set_active_skill_hit(2); // the lock-only variant without vision
    bl1->set_bl_state(BulletState::Active);
    bl1->set_frames_in_bl_state(0);
    bl1->set_x(bulletX);
    bl1->set_y(bulletY);
    bl1->set_q_w(1);
    bl1->set_team_id(2);
    bl1->set_offender_ud(0);
    bl1->set_originated_render_frame_id(startRdf->id());

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);
    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_bullet_count(bulletIdCounter - 1);
    startRdf->set_pickable_id_counter(pickableIdCounter);
    return startRdf;
}

bool runGolemVerdictScenario(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, const GolemVerdictScenario scenario, const char* label, const int expectedHpDelta, const int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto* startRdf = mockGolemVerdictStartRdf(scenario, theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    const auto chSpecies = globalPrimitiveConsts->ch_species();
    const auto golemSpecies = chSpecies.golem();
    auto characterConfigs = globalConfigConsts->character_configs();
    const auto golemCc = characterConfigs[golemSpecies];

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int loopRdfCnt = outerTimerRdfId + 16;
    int newChaserRdfId = 0;
    int minGolemHp = golemCc.hp();
    bool scenarioOk = true;
    while (outerTimerRdfId < loopRdfCnt) {
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, 0, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        JPH_ASSERT(nullptr != outerTimerRdf);
        auto& golemChd = outerTimerRdf->npcs(0).chd();
        minGolemHp = std::min<int>(minGolemHp, golemChd.hp());
        outerTimerRdfId++;
    }
    const int expectedHp = golemCc.hp() + expectedHpDelta;
    if (minGolemHp != expectedHp) {
        std::cerr << "GolemVerdictScenario(" << label << ")/expected hp=" << expectedHp << ", got " << minGolemHp << std::endl;
        scenarioOk = false;
    }
    std::cout << "GolemVerdictScenario(" << label << ")/hpAtStart=" << golemCc.hp() << ", hpAtEnd=" << minGolemHp << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return scenarioOk;
}

bool runTestCase60(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    bool ok = runGolemVerdictScenario(reusedBattle, hulls, GVS_ShieldArmOnly, "shieldArmOnly", 0, inSingleJoinIndex, theAllocator);
    ok &= runGolemVerdictScenario(reusedBattle, hulls, GVS_CapsuleOnly, "capsuleOnly", -8, inSingleJoinIndex, theAllocator);
    ok &= runGolemVerdictScenario(reusedBattle, hulls, GVS_CapsulePlusHead, "capsulePlusHead", -10, inSingleJoinIndex, theAllocator);
    if (!ok) {
        std::cerr << "Failed TestCase60: multipart shield-absorb & hurtbox-yield verdicts" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase60: shield arm absorbs, capsule yields 80%, capsule+head yields max 100%" << std::endl << std::endl;
    return true;
}

RenderFrame* mockDodgeAnnihilateStartRdf(const bool inDodgingState, google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 1;
    auto* startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t pickableIdCounter = 1;
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;

    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(+0);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(inDodgingState ? CharacterState::Sliding : CharacterState::Idle1);
    playerCh1->set_frames_in_ch_state(7); // ">= startup_frames(6)" as required by "shouldGrantDodgeByBulletHit" (startup must have ELAPSED)
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_ground_ud(1); // dodge requires "0 != ground_ud"; recomputed from the floor contact on the next step anyway
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    playerCh1->set_active_skill_id(findHopperMissileDemoSkillId());
    playerCh1->set_active_skill_hit(2);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_w(1);

    // Two hostile (team 2) bullets overlapping the player's capsule at spawn; each deals Damage=10 unless annihilated.
    auto bl1 = startRdf->mutable_bullets(0);
    bl1->set_id(bulletIdCounter++);
    bl1->set_skill_id(findHopperMissileDemoSkillId());
    bl1->set_active_skill_hit(2);
    bl1->set_bl_state(BulletState::Active);
    bl1->set_frames_in_bl_state(0);
    bl1->set_x(+0);
    bl1->set_y(120);
    bl1->set_q_w(1);
    bl1->set_team_id(2);
    bl1->set_offender_ud(0);
    bl1->set_originated_render_frame_id(startRdf->id());

    auto bl2 = startRdf->mutable_bullets(1);
    bl2->set_id(bulletIdCounter++);
    bl2->set_skill_id(findHopperMissileDemoSkillId());
    bl2->set_active_skill_hit(2);
    bl2->set_bl_state(BulletState::Active);
    bl2->set_frames_in_bl_state(0);
    bl2->set_x(+1);
    bl2->set_y(121);
    bl2->set_q_w(1);
    bl2->set_team_id(2);
    bl2->set_offender_ud(0);
    bl2->set_originated_render_frame_id(startRdf->id());

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_bullet_count(bulletIdCounter - 1);
    startRdf->set_pickable_id_counter(pickableIdCounter);
    return startRdf;
}

bool runDodgeAnnihilateScenario(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, const bool inDodgingState, const char* label, const int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto* startRdf = mockDodgeAnnihilateStartRdf(inDodgingState, theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    const auto chSpecies = globalPrimitiveConsts->ch_species();
    auto characterConfigs = globalConfigConsts->character_configs();
    auto cc1 = characterConfigs[chSpecies.bountyhunter()];

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int loopRdfCnt = outerTimerRdfId + 12;
    int newChaserRdfId = 0;
    int minP1Hp = cc1.hp();
    bool sawDodgeFrames = false;
    int maxDodgeGaugeCharged = 0;
    bool scenarioOk = true;
    while (outerTimerRdfId < loopRdfCnt) {
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, 0, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        JPH_ASSERT(nullptr != outerTimerRdf);
        auto& p1Chd = outerTimerRdf->players(0).chd();
        if (0 < p1Chd.frames_invincible()) sawDodgeFrames = true;
        if (p1Chd.has_super_atk_gauge()) {
            if (p1Chd.super_atk_gauge().gauge_charged() > maxDodgeGaugeCharged) {
                maxDodgeGaugeCharged = p1Chd.super_atk_gauge().gauge_charged();
            }
        }
        if (inDodgingState) {
            if (cc1.hp() != p1Chd.hp()) {
                std::cerr << "DodgeAnnihilate(" << label << ")/dodge must annihilate ALL bullet damage, but hp=" << p1Chd.hp() << " at rdf=" << outerTimerRdfId << std::endl;
                scenarioOk = false;
            }
            if (CharacterState::Atked1 == p1Chd.ch_state()) {
                std::cerr << "DodgeAnnihilate(" << label << ")/dodge must annihilate stun frames, but ch_state=Atked1 at rdf=" << outerTimerRdfId << std::endl;
                scenarioOk = false;
            }
        }
        minP1Hp = std::min<int>(minP1Hp, p1Chd.hp());
        outerTimerRdfId++;
    }
    if (inDodgingState && !sawDodgeFrames) {
        std::cerr << "DodgeAnnihilate(" << label << ")/dodge frames were never granted" << std::endl;
        scenarioOk = false;
    }
    if (inDodgingState && maxDodgeGaugeCharged != cc1.dodge_reward_gauge_inc()) {
        std::cerr << "DodgeAnnihilate(" << label << ")/perfect dodge paid " << maxDodgeGaugeCharged << " gauge, expected CharacterConfig.DodgeRewardGaugeInc=" << cc1.dodge_reward_gauge_inc() << std::endl;
        scenarioOk = false;
    }
    if (!inDodgingState && minP1Hp >= cc1.hp()) {
        std::cerr << "DodgeAnnihilate(" << label << ")/contrast case: bullets never dealt damage, so the dodge case proves nothing" << std::endl;
        scenarioOk = false;
    }
    std::cout << "DodgeAnnihilate(" << label << ")/hpAtStart=" << cc1.hp() << ", hpAtEnd=" << minP1Hp << ", sawDodgeFrames=" << sawDodgeFrames << ", maxDodgeGaugeCharged=" << maxDodgeGaugeCharged << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return scenarioOk;
}

bool runTestCase61(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    bool ok = runDodgeAnnihilateScenario(reusedBattle, hulls, true, "dodging", inSingleJoinIndex, theAllocator);
    ok &= runDodgeAnnihilateScenario(reusedBattle, hulls, false, "contrastNoDodge", inSingleJoinIndex, theAllocator);
    if (!ok) {
        std::cerr << "Failed TestCase61: dodge annihilate-all" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase61: dodge annihilates ALL bullet damage/stun/pushback; contrast bullets deal damage without dodge" << std::endl << std::endl;
    return true;
}

bool runTestCase62(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto* startRdf = TestHelper::NewPreallocatedRdf(1, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(-50);
    playerCh1->set_y(100);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_w(1);

    uint32_t bulletIdCounter = 1;
    auto bl1 = startRdf->mutable_bullets(0);
    bl1->set_id(bulletIdCounter++);
    bl1->set_skill_id(findMeleeBladeSkillId());
    bl1->set_active_skill_hit(1);
    bl1->set_bl_state(BulletState::Active);
    bl1->set_frames_in_bl_state(0);
    bl1->set_x(+0);
    bl1->set_y(120);
    bl1->set_q_w(1);
    bl1->set_team_id(2);
    bl1->set_offender_ud(0);
    bl1->set_originated_render_frame_id(startRdf->id());

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_bullet_count(bulletIdCounter - 1);
    startRdf->set_pickable_id_counter(1);

    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    int outerTimerRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int loopRdfCnt = outerTimerRdfId + 5;
    int newChaserRdfId = 0;
    int finalBulletCount = -1;
    int firstSteppedRdfBulletCount = -1;
    bool scenarioOk = true;
    while (outerTimerRdfId < loopRdfCnt) {
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, 0, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_ChaseRolledBackRdfs(reusedBattle, &newChaserRdfId, true);
        FRONTEND_Step(reusedBattle);
        auto outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        JPH_ASSERT(nullptr != outerTimerRdf);
        finalBulletCount = outerTimerRdf->bullet_count();
        if (globalPrimitiveConsts->starting_render_frame_id() + 1 == outerTimerRdfId) firstSteppedRdfBulletCount = finalBulletCount;
        if (cc1.hp() != outerTimerRdf->players(0).chd().hp()) {
            std::cerr << "MeleeNoOffender/expected no damage, but hp=" << outerTimerRdf->players(0).chd().hp() << " at rdf=" << outerTimerRdfId << std::endl;
            scenarioOk = false;
        }
        outerTimerRdfId++;
    }
    if (0 != finalBulletCount) {
        std::cerr << "MeleeNoOffender/expected the offender-less melee bullet to be retired, but bullet_count=" << finalBulletCount << std::endl;
        scenarioOk = false;
    }
    if (0 != firstSteppedRdfBulletCount) {
        std::cerr << "MeleeNoOffender/expected the bullet to be retired on the first stepped rdf, but bullet_count=" << firstSteppedRdfBulletCount << std::endl;
        scenarioOk = false;
    }
    std::cout << "MeleeNoOffender/firstSteppedRdfBulletCount=" << firstSteppedRdfBulletCount << ", finalBulletCount=" << finalBulletCount << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    if (!scenarioOk) {
        std::cerr << "Failed TestCase62: melee bullet without a live character offender must retire as a no-op" << std::endl;
        exit(1);
    }
    std::cout << "Passed TestCase62: melee bullet with offender_ud=0 retires as a no-op without terminating the process" << std::endl << std::endl;
    return true;
}

bool runSkillTreeScenario(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator, const uint64_t seedTreeState, const CharacterState expectedStateAfterPlainB, const CharacterState expectedStateAfterUpB, const CharacterState forbiddenState, const bool checkForbidden) {
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    initTest63Data(initializerMapData, hulls, theAllocator, seedTreeState);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    const uint64_t cPlainB = BaseBattleCollisionFilter::encodeInput(0, 0, 0, 1, 0, 0, 0, 0, 0, 0);
    const uint64_t cUpB = BaseBattleCollisionFilter::encodeInput(0, 1, 0, 1, 0, 0, 0, 0, 0, 0);
    const int startRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int maxRdfId = startRdfId + 10 * globalPrimitiveConsts->battle_dynamics_fps();

    // Phases: 0 = wait for landing, 1 = press plain B this rdf, 2 = watch the resulting attack,
    // 3 = wait for recovery, 4 = press Up+B this rdf, 5 = watch the resulting attack.
    int phase = 0;
    bool sawExpected1 = false, sawExpected2 = false, sawForbidden = false;
    int newChaserRdfId = 0;
    int outerTimerRdfId = startRdfId;
    std::cout << "TestCase63/scenario loop begins, seedTreeState=" << seedTreeState << std::endl;
    while (outerTimerRdfId < maxRdfId) {
        uint64_t inSingleInput = 0;
        if (1 == phase) {
            inSingleInput = cPlainB;
        } else if (4 == phase) {
            inSingleInput = cUpB;
        }

        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        const CharacterDownsync& chd = outerTimerRdf->players(0).chd();

        // The seeded value must survive every curr->next copy unchanged for the whole battle.
        JPH_ASSERT(seedTreeState == chd.skill_tree_state());
        if (checkForbidden && forbiddenState == chd.ch_state()) sawForbidden = true;

        switch (phase) {
        case 0:
            if (CharacterState::Idle1 == chd.ch_state()) { phase = 1; std::cout << "TestCase63/landed at rdfId=" << outerTimerRdfId << std::endl; }
            break;
        case 1:
            phase = 2; // pressed plain B this rdf; the skill fires a few rdfs later
            std::cout << "TestCase63/plain B pressed at rdfId=" << outerTimerRdfId << std::endl;
            break;
        case 2:
            if (expectedStateAfterPlainB == chd.ch_state()) sawExpected1 = true;
            if (CharacterState::Atk1 == chd.ch_state() || CharacterState::Atk2 == chd.ch_state() || CharacterState::Atk6 == chd.ch_state()) { phase = 3; std::cout << "TestCase63/after plain B ch_state=" << (int)chd.ch_state() << " at rdfId=" << outerTimerRdfId << std::endl; }
            break;
        case 3:
            if (CharacterState::Idle1 == chd.ch_state()) phase = 4;
            break;
        case 4:
            phase = 5; // pressed Up+B this rdf
            std::cout << "TestCase63/Up+B pressed at rdfId=" << outerTimerRdfId << std::endl;
            break;
        case 5:
            if (expectedStateAfterUpB == chd.ch_state()) sawExpected2 = true;
            if (CharacterState::Atk1 == chd.ch_state() || CharacterState::Atk2 == chd.ch_state() || CharacterState::Atk6 == chd.ch_state()) { phase = 6; std::cout << "TestCase63/after Up+B ch_state=" << (int)chd.ch_state() << " at rdfId=" << outerTimerRdfId << std::endl; }
            break;
        default:
            break;
        }

        outerTimerRdfId++;
        if (6 == phase) break;
    }

    std::cout << "TestCase63/scenario loop ends at rdfId=" << outerTimerRdfId << ", phase=" << phase << ", sawExpected1=" << sawExpected1 << ", sawExpected2=" << sawExpected2 << ", sawForbidden=" << sawForbidden << std::endl;
    JPH_ASSERT(sawExpected1);
    JPH_ASSERT(sawExpected2);
    JPH_ASSERT(!sawForbidden);

    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

bool runTestCase63(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    No ladder is authored in the base tables: "CharacterConfig.encoded_pattern_skill_tree_claim_mask" and
    "tree_mask_skill_transit" are the authoring surface for real progression content, and shipping one here would
    re-baseline the rest of the suite. This test therefore pins the two properties that must hold while they are
    empty: a seeded "skill_tree_state" survives every curr->next copy for the whole battle, and it does not perturb
    the authored "init_skill_transit" resolution.

    Once content is authored, the ladder mechanism ("claim mask & state" keying "tree_mask_skill_transit") is
    exercised through the same scenarios by expecting the upgraded skill for the seeded mask.
    */
    // Scenario A: tree=0 -> plain B is Atk1, Up+B is the authored DragonPunch.
    runSkillTreeScenario(reusedBattle, hulls, inSingleJoinIndex, theAllocator, 0, CharacterState::Atk1, CharacterState::Atk6, CharacterState::Atk1, false);

    // Scenario B: an arbitrary non-zero mask leaves the same kit in place while no ladder claims the pattern.
    const uint64_t seedTreeState = (1ULL << 0) | (1ULL << 48);
    runSkillTreeScenario(reusedBattle, hulls, inSingleJoinIndex, theAllocator, seedTreeState, CharacterState::Atk1, CharacterState::Atk6, CharacterState::Atk1, false);

    std::cout << "Passed TestCase63: seeded skill_tree_state is copy-stable and inert while no skill-tree ladder is authored\n" << std::endl;
    return true;
}

bool runTestCase64(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    [Deterministic exhausted-drop assignment] "BaseBattle::calcDeterministicExhaustedDropPkt" must be:
    - pure: the same (ud, speciesId, currRdfId) yields the same pickup type on every call;
    - "pkts().none()" for a species with no drop table, i.e. an unconfigured species never drops.

    The weighted draw needs an authored table, so it is covered by content-dependent cases instead of here;
    this case pins the two invariants that must hold with no drop tables configured at all.
    */
    const int baseRdfId = globalPrimitiveConsts->starting_render_frame_id() + 100;
    const uint32_t unconfiguredSpecies = 0xFFFFFFFu;

    for (int rdfId = baseRdfId; rdfId < baseRdfId + 500; ++rdfId) {
        for (uint64_t udSeed = 1; udSeed <= 20; ++udSeed) {
            const uint32_t pkt1 = reusedBattle->calcDeterministicExhaustedDropPkt(udSeed, unconfiguredSpecies, rdfId);
            const uint32_t pkt2 = reusedBattle->calcDeterministicExhaustedDropPkt(udSeed, unconfiguredSpecies, rdfId);
            if (pkt1 != pkt2) {
                std::cerr << "Failed TestCase64: purity violation at rdfId=" << rdfId << ", udSeed=" << udSeed << ": " << pkt1 << " vs " << pkt2 << std::endl;
                exit(1);
            }
            if (globalPrimitiveConsts->pkts().none() != pkt1) {
                std::cerr << "Failed TestCase64: an unconfigured species must resolve to \"pkts().none()\", got " << pkt1 << " at rdfId=" << rdfId << ", udSeed=" << udSeed << std::endl;
                exit(1);
            }
        }
    }

    std::cout << "Passed TestCase64: deterministic exhausted-drop resolution (pure; unconfigured species always resolves to \"None\")" << std::endl << std::endl;
    return true;
}

bool runTestCase65(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    [Attack land-stop] "processInertiaWalking" returns before assigning any friction while "0 < frames_to_recover",
    so an attacking character keeps whatever "self_lock_vel_x" its skill imparted and only loses it when the state
    exits -- or never, if the recovery expires while still airborne. The fall-stopping branch added there gives the
    body "fallstopping_ch_friction" once it is back on the ground inside its landing window, which has to stop the
    lunge DURING the attack state, not at its exit.

    The driver is "BladeGirlDragonPunch", the one hop in the base "ConfigConsts" table (the wolf's hop lives only in
    "PbSkillsOverride", which "PbConstsWriter" does not serialize, so the C++ table cannot see it). The case authors
    the character already in the attack with an INFLATED "frames_to_recover", because the punch as shipped lands on
    the very rdf its own recovery expires and would therefore never reach the branch:
    - the character is authored mid-attack with the skill pinned, so the timeline is exact;
    - the hop is observed (airborne) and its carry is the authored "self_lock_vel_x";
    - the first grounded rdf inside "fallstopping_rdf_countdown" must still have "frames_to_recover > 0";
    - one rdf later the horizontal velocity must be ~0 while "ch_state" is STILL the attack state.
    */
    /*
    The hop is picked by SHAPE rather than by its numeric id: it is the only skill in the table whose hit has a
    positive "self_lock_vel_y". Re-identifying it here also pins the assumption the case is built on.
    */
    const Skill* hopSkill = nullptr;
    for (const auto& pair : globalConfigConsts->skill_configs()) {
        const Skill& cand = pair.second;
        if (0 >= cand.hits_size() || 0 >= cand.hits(0).self_lock_vel_y()) continue;
        if (nullptr != hopSkill) {
            std::cerr << "Failed TestCase65: more than one skill hops (id=" << hopSkill->id() << " and id=" << cand.id() << ")" << std::endl;
            exit(1);
        }
        hopSkill = &cand;
    }
    if (nullptr == hopSkill) {
        std::cerr << "Failed TestCase65: no skill with a positive self_lock_vel_y in \"skill_configs\"" << std::endl;
        exit(1);
    }
    const BulletConfig& hopHit = hopSkill->hits(0);
    // The shipped punch lands as its recovery expires; a longer recovery puts the touchdown well inside the state.
    const int authoredFramesToRecover = hopSkill->recovery_frames() + 20;
    std::cout << "TestCase65/skill id=" << hopSkill->id() << ", bound_ch_state=" << (int)hopSkill->bound_ch_state()
              << ", startup=" << hopHit.startup_frames() << ", active=" << hopHit.active_frames()
              << ", cooldown=" << hopHit.cooldown_frames() << ", recovery=" << hopSkill->recovery_frames()
              << ", authored_frames_to_recover=" << authoredFramesToRecover
              << ", self_lock_x=" << hopHit.self_lock_vel_x() << ", self_lock_y=" << hopHit.self_lock_vel_y() << std::endl;

    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto startRdf = mockHopLandingStartRdf(theAllocator, *hopSkill, authoredFramesToRecover);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    const CharacterState atkState = hopSkill->bound_ch_state();
    const int startRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int maxRdfId = startRdfId + 4 * globalPrimitiveConsts->battle_dynamics_fps();
    // Thresholds are relative to the authored "self_lock_vel_x" so the case does not encode the unit convention of
    // the table it runs against ("PbSkills" in the C++ import is not PPU-rectified; "PbSkillsOverride" is).
    const float minLungeSpeedX = 0.5f * hopHit.self_lock_vel_x();
    const float stoppedSpeedX = 0.05f * hopHit.self_lock_vel_x();

    bool sawAirborne = false, sawTouchdown = false, stoppedWhileAttacking = false;
    float maxAirSpeedX = 0.0f, touchdownSpeedX = 0.0f;
    int touchdownRdfId = -1, touchdownFramesToRecover = 0, stopRdfFramesToRecover = 0;
    int newChaserRdfId = 0;
    int outerTimerRdfId = startRdfId;
    while (outerTimerRdfId < maxRdfId && !stoppedWhileAttacking) {
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, 0, &newChaserRdfId);
        JPH_ASSERT(cmdInjected);
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        const CharacterDownsync& chd = outerTimerRdf->players(0).chd();
        const bool inAtkState = (atkState == chd.ch_state());
        // Before the active phase the authored state is just a wind-up, so nothing about the landing is meaningful yet.
        const bool hopWindow = inAtkState && hopHit.startup_frames() <= chd.frames_in_ch_state();
        const float relVelX = chd.vel_x() - chd.ground_vel_x();

        if (0 == (outerTimerRdfId % 10)) {
            std::cout << "TestCase65/rdf=" << outerTimerRdfId << ", cs=" << (int)chd.ch_state() << ", fc=" << chd.frames_in_ch_state()
                      << ", fr=" << chd.frames_to_recover() << ", gud=" << chd.ground_ud()
                      << ", fscd=" << chd.fallstopping_rdf_countdown() << ", vx=" << relVelX
                      << ", vy=" << (chd.vel_y() - chd.ground_vel_y()) << std::endl;
        }

        if (hopWindow) {
            if (0 == chd.ground_ud()) {
                sawAirborne = true;
                const float cand = std::abs(relVelX);
                if (maxAirSpeedX < cand) maxAirSpeedX = cand;
            } else if (sawAirborne && !sawTouchdown && 0 < chd.fallstopping_rdf_countdown()) {
                sawTouchdown = true;
                touchdownRdfId = outerTimerRdfId;
                touchdownFramesToRecover = chd.frames_to_recover();
                touchdownSpeedX = std::abs(relVelX);
                std::cout << "TestCase65/touchdown at rdfId=" << outerTimerRdfId << ", relVelX=" << relVelX
                          << ", frames_in_ch_state=" << chd.frames_in_ch_state()
                          << ", frames_to_recover=" << chd.frames_to_recover()
                          << ", fallstopping_rdf_countdown=" << chd.fallstopping_rdf_countdown() << std::endl;
            }
        }

        if (sawTouchdown && inAtkState && 1 <= (outerTimerRdfId - touchdownRdfId) && std::abs(relVelX) < stoppedSpeedX) {
            stoppedWhileAttacking = true;
            stopRdfFramesToRecover = chd.frames_to_recover();
            std::cout << "TestCase65/stopped at rdfId=" << outerTimerRdfId << ", relVelX=" << relVelX
                      << ", frames_to_recover=" << chd.frames_to_recover() << std::endl;
        }

        outerTimerRdfId++;
    }

    std::cout << "TestCase65/sawAirborne=" << sawAirborne << ", maxAirSpeedX=" << maxAirSpeedX
              << ", sawTouchdown=" << sawTouchdown << ", touchdownSpeedX=" << touchdownSpeedX
              << ", touchdownFramesToRecover=" << touchdownFramesToRecover
              << ", stoppedWhileAttacking=" << stoppedWhileAttacking
              << ", stopRdfFramesToRecover=" << stopRdfFramesToRecover << std::endl;

    JPH_ASSERT(sawAirborne);
    JPH_ASSERT(minLungeSpeedX < maxAirSpeedX);
    JPH_ASSERT(sawTouchdown);
    // The precondition of the branch under test: the touchdown happened before the recovery ran out.
    JPH_ASSERT(0 < touchdownFramesToRecover);
    // The carry was still there on the touchdown rdf, i.e. the stop below is the brake doing work.
    JPH_ASSERT(minLungeSpeedX < touchdownSpeedX);
    JPH_ASSERT(stoppedWhileAttacking);
    JPH_ASSERT(0 < stopRdfFramesToRecover);

    std::cout << "Passed TestCase65: an attack that lands inside its recovery loses its self-lock lunge on touchdown while still in the attack state\n" << std::endl;

    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

RenderFrame* mockCharacterLandingStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto* startRdf = TestHelper::NewPreallocatedRdf(1, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;
    uint32_t pickableIdCounter = 1;
    auto characterConfigs = globalConfigConsts->character_configs();

    /*
    The foothold: "HeadQuarter1" is static and vision-less, so as an "NIdle" NPC it neither moves nor reacts and
    the player's "ground_ud" is exactly this NPC's user data for as long as he stands on its head.
    */
    auto npc1 = startRdf->mutable_npcs(0);
    npc1->set_id(npcIdCounter++);
    npc1->set_goal_as_npc(NpcGoal::NIdle);
    auto npcCh1 = npc1->mutable_chd();
    auto npcCh1Species = chSpecies.headquarter1();
    auto npcCc1 = characterConfigs[npcCh1Species];
    npcCh1->set_x(0);
    npcCh1->set_y(100); // feet on the flat floor hull, whose top surface is y=100
    npcCh1->set_speed(npcCc1.speed());
    npcCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    npcCh1->set_frames_to_recover(0);
    npcCh1->set_q_w(1);
    npcCh1->set_aiming_q_w(1);
    npcCh1->set_hp(npcCc1.hp());
    npcCh1->set_species_id(npcCh1Species);
    npcCh1->set_bullet_team_id(2);

    /*
    The falling player: dropped from just above the NPC's head with BOTH air quotas spent, i.e. the state left
    behind by an air jump and an air dash.
    */
    const float npcTopY = 100 + 2 * (npcCc1.capsule_half_height() + npcCc1.capsule_radius());
    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(0);
    playerCh1->set_y(npcTopY + 20);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(CharacterState::InAirIdle1NoJump);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    playerCh1->set_remaining_air_jump_quota(0);
    playerCh1->set_remaining_air_dash_quota(0);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_w(1);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);
    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);
    return startRdf;
}

bool runTestCase67(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& hulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    [Air jump/dash quota refill] "postStepSingleChdStateCorrection" refills both quotas on a landing. A character's
    body is a supported foothold (landing/fall-stopping runs on it) but never a quota-refill surface: refilling there
    would let a player hop an enemy's head for unlimited air jumps and air dashes. Only terrain landings (or entering
    an "onWallSet" state) may refill.

    The case drops a quota-spent player onto a static NPC's head, then walks him off and lets him land on the flat
    floor:
    - while "ground_ud" is the NPC's user data, both quotas must stay at 0;
    - the contrasting terrain landing must refill both, otherwise the case would also pass on a build that never
      refills anything.
    */
    const uint64_t npcUd = APP_CalcNpcUserData(1);
    const uint64_t floorUd = 1; // the first hull of "hulls" is the flat floor, i.e. static collider 1

    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto startRdf = mockCharacterLandingStartRdf(theAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    seedAirMobilityClaims(initializerMapData, /*airJump=*/true, /*airDash=*/true);  // refills and asserts both quotas
    reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

    const int startRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const int maxRdfId = startRdfId + 20 * globalPrimitiveConsts->battle_dynamics_fps();
    const uint64_t walkOffCmd = 3; // "dx = +2" in "BaseBattleCollisionFilter::encodeInput"
    const int quotaSpentOnCharacterRdfCnt = 30;

    int newChaserRdfId = 0;
    int outerTimerRdfId = startRdfId;
    int characterLandingRdfId = 0, floorLandingRdfId = 0;
    int airJumpQuotaAtCharacterLanding = -1, airDashQuotaAtCharacterLanding = -1;
    int airJumpQuotaAtFloorLanding = -1, airDashQuotaAtFloorLanding = -1;
    bool refilledWhileOnCharacter = false;
    uint64_t oldGroundUd = 0;

    while (outerTimerRdfId < maxRdfId && 0 == floorLandingRdfId) {
        uint64_t inSingleInput = 0;
        if (0 != characterLandingRdfId && (characterLandingRdfId + quotaSpentOnCharacterRdfCnt) <= outerTimerRdfId) {
            inSingleInput = walkOffCmd;
        }

        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, inSingleInput, &newChaserRdfId);
        if (!cmdInjected) {
            std::cerr << "TestCase67/Failed to inject cmd for outerTimerRdfId=" << outerTimerRdfId << ", inSingleInput=" << inSingleInput << std::endl;
            exit(1);
        }
        FRONTEND_Step(reusedBattle);

        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        const CharacterDownsync& chd = outerTimerRdf->players(0).chd();

        if (0 == characterLandingRdfId && 0 == oldGroundUd && npcUd == chd.ground_ud()) {
            characterLandingRdfId = outerTimerRdfId;
            airJumpQuotaAtCharacterLanding = chd.remaining_air_jump_quota();
            airDashQuotaAtCharacterLanding = chd.remaining_air_dash_quota();
            std::cout << "TestCase67/touchdown on the character at rdfId=" << outerTimerRdfId
                      << ", airJumpQuota=" << airJumpQuotaAtCharacterLanding
                      << ", airDashQuota=" << airDashQuotaAtCharacterLanding << std::endl;
        }

        if (npcUd == chd.ground_ud() && (0 < chd.remaining_air_jump_quota() || 0 < chd.remaining_air_dash_quota())) {
            refilledWhileOnCharacter = true;
        }

        if (0 == floorLandingRdfId && 0 == oldGroundUd && floorUd == chd.ground_ud()) {
            floorLandingRdfId = outerTimerRdfId;
            airJumpQuotaAtFloorLanding = chd.remaining_air_jump_quota();
            airDashQuotaAtFloorLanding = chd.remaining_air_dash_quota();
            std::cout << "TestCase67/touchdown on the floor at rdfId=" << outerTimerRdfId
                      << ", airJumpQuota=" << airJumpQuotaAtFloorLanding
                      << ", airDashQuota=" << airDashQuotaAtFloorLanding << std::endl;
        }

        oldGroundUd = chd.ground_ud();
        outerTimerRdfId++;
    }

    std::cout << "TestCase67/characterLandingRdfId=" << characterLandingRdfId << ", floorLandingRdfId=" << floorLandingRdfId
              << ", refilledWhileOnCharacter=" << refilledWhileOnCharacter << std::endl;

    JPH_ASSERT(0 != characterLandingRdfId);
    JPH_ASSERT(0 == airJumpQuotaAtCharacterLanding);
    JPH_ASSERT(0 == airDashQuotaAtCharacterLanding);
    JPH_ASSERT(!refilledWhileOnCharacter);
    JPH_ASSERT(0 != floorLandingRdfId);
    JPH_ASSERT(0 < airJumpQuotaAtFloorLanding);
    JPH_ASSERT(0 < airDashQuotaAtFloorLanding);

    std::cout << "Passed TestCase67: landing on a character never refills the air jump/dash quotas, while a terrain landing does\n" << std::endl;

    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}

bool runTestCase68(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& inUnusedHulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    [TWO-NPC SANDWICH & CHARACTER FOOTHOLD] Replays the live OfflineMapScene reproduction with frontend gravity
    scale (PPU=32) and BlackSaber1 density (32 vs default 0.5): two same-team BlackSaber1s are sensors to each other,
    so they overlap at x=22.504 and x=22.565 on a slip-jumpable floor (DestroyedAvalon barrier 5: x in [17,26], y in [-2,0]).

    Two overlapping heavy NPCs are allowed to body-block the player horizontally (kill them or jump out), but:
    - Phase 0: dropping onto the pair from above and holding right must let the player walk off the heads and clear them.
    - Phase 1: a player wedged at (22.527, 0.861) with spent air quotas must fall onto the terrain floor (no levitation
      on a skewed ankle normal, no false "InAirIdle1ByJump") and be able to GROUND-JUMP out without any air quota.
    - Phase 2: a player landing on a lone NPC's head gets the grounded fall-stopping transition ("Idle1"/"Walking")
      without refilling air quotas, and slips off when holding a direction.
    */
    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto sp = chSpecies.blacksaber1_test_no_vision();
    CharacterConfig* mutCc = nullptr;
    for (auto& kv : *const_cast<ConfigConsts*>(globalConfigConsts)->mutable_character_configs()) {
        if (kv.first == sp) { mutCc = &kv.second; break; }
    }
    JPH_ASSERT(nullptr != mutCc);
    const float oldDensity = mutCc->collider_density();
    mutCc->set_collider_density(32.0f);
    auto* mutPc = const_cast<PrimitiveConsts*>(globalPrimitiveConsts);
    const float oldGravityY = mutPc->gravity_y();
    mutPc->set_gravity_y(oldGravityY / 32.0f);

    std::vector<float> floorHull = { 17.0f, -2.0f, 17.0f, 0.0f, 26.0f, 0.0f, 26.0f, -2.0f };
    std::vector<std::vector<float>> mapHulls = { floorHull };
    const uint64_t floorUd = 1;
    const float clearX = 32.0f; // right of npc2.x (22.565) + npcRadius (6) + margin

    const char* phaseNames[3] = { "dropOntoPairThenRight", "sandwichGroundJumpOut", "singleHeadFallStopping" };
    bool phasePassed[3] = { false, false, false };
    std::string phaseDetail[3];

    for (int phase = 0; phase < 3; phase++) {
        WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
        auto startRdf = TestHelper::NewPreallocatedRdf(1, 8, 8, theAllocator);
        startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
        uint32_t npcIdCounter = 1;
        uint32_t bulletIdCounter = 1;
        uint32_t pickableIdCounter = 1;
        auto characterConfigs = globalConfigConsts->character_configs();

        const int npcCnt = (2 == phase ? 1 : 2);
        const float npcXs[2] = { (2 == phase ? 20.0f : 22.5041065f), 22.5646687f };
        const int npcFics[2] = { 33, 44 };
        for (int i = 0; i < npcCnt; i++) {
            auto npc = startRdf->mutable_npcs(i);
            npc->set_id(npcIdCounter++);
            npc->set_goal_as_npc(NpcGoal::NIdle);
            auto chd = npc->mutable_chd();
            auto cc = characterConfigs[sp];
            chd->set_x(npcXs[i]);
            chd->set_y(-0.01f);
            chd->set_speed(cc.speed());
            chd->set_ch_state(CharacterState::Atk1);
            chd->set_frames_in_ch_state(npcFics[i]);
            chd->set_frames_to_recover(1000);
            chd->set_q_w(1);
            chd->set_aiming_q_w(1);
            chd->set_hp(cc.hp());
            chd->set_species_id(sp);
            chd->set_bullet_team_id(3);
            chd->set_ground_ud(floorUd);
        }

        auto player1 = startRdf->mutable_players(0);
        auto pchd = player1->mutable_chd();
        auto psp = chSpecies.bountyhunter();
        auto pcc = characterConfigs[psp];
        if (1 == phase) {
            pchd->set_x(22.5268326f);
            pchd->set_y(0.86102736f);
        } else {
            pchd->set_x((2 == phase ? 20.0f : 22.53f));
            pchd->set_y(34.0f);
            pchd->set_vel_y(-5.0f);
        }
        pchd->set_speed(pcc.speed());
        pchd->set_ch_state(CharacterState::InAirIdle1ByJump);
        pchd->set_frames_in_ch_state(10);
        pchd->set_frames_to_recover(0);
        pchd->set_q_w(1);
        pchd->set_aiming_q_w(1);
        pchd->set_hp(134);
        pchd->set_species_id(psp);
        pchd->set_bullet_team_id(1);
        pchd->set_ground_ud(1 == phase ? APP_CalcNpcUserData(1) : 0);
        pchd->set_remaining_air_jump_quota(0);
        pchd->set_remaining_air_dash_quota(0);
        player1->set_join_index(1);
        player1->set_revival_x(pchd->x());
        player1->set_revival_y(pchd->y());
        player1->set_revival_q_w(1);

        startRdf->set_npc_id_counter(npcIdCounter);
        startRdf->set_npc_count(npcIdCounter - 1);
        startRdf->set_bullet_id_counter(bulletIdCounter);
        startRdf->set_pickable_id_counter(pickableIdCounter);

        TestHelper::AddHullsToWsReq(initializerMapData, mapHulls, std::vector<bool>(mapHulls.size(), true), std::vector<bool>(mapHulls.size(), true));
        initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    seedAirMobilityClaims(initializerMapData, /*airJump=*/true, /*airDash=*/true);  // refills and asserts both quotas
        reusedBattle->ResetStartRdf(initializerMapData, inSingleJoinIndex, selfPlayerId, selfCmdAuthKey);

        const int startRdfId = globalPrimitiveConsts->starting_render_frame_id();
        const int maxStep = 90;
        const uint64_t npc1Ud = APP_CalcNpcUserData(1);
        int newChaserRdfId = 0;
        int clearStep = -1, touchdownStep = -1, groundedOnHeadStep = -1, leftHeadStep = -1;
        bool settledOnFloorBeforeJump = false;
        float maxYAfterJump = -1e9f, settledY = 0.0f;
        uint32_t minAirJumpQuota = 1;

        for (int step = 0; step <= maxStep; step++) {
            uint64_t cmd = 0;
            if (0 == phase && step >= 12) {
                cmd = 3; // hold right
            } else if (1 == phase) {
                if (step < 21) cmd = 3;                      // hold right while settling onto the floor
                else if (step < 37) cmd = (3 | (1u << 4));   // hold right + BtnA (ground jump; air quota is 0)
                else cmd = 3;
            } else if (2 == phase && 0 <= touchdownStep && step >= touchdownStep + 12) {
                cmd = 3; // after landing on the lone head, hold right to slip off
            }
            if (!FRONTEND_UpsertSelfCmd(reusedBattle, cmd, &newChaserRdfId)) {
                std::cerr << "TestCase68/failed to inject cmd at phase=" << phase << ", step=" << step << std::endl;
                exit(1);
            }
            FRONTEND_Step(reusedBattle);
            const int rid = startRdfId + step;
            RenderFrame* rdf = reusedBattle->rdfBuffer.GetByFrameId(rid);
            const auto& ch = rdf->players(0).chd();
            const bool groundedState = (CharacterState::Idle1 == ch.ch_state() || CharacterState::Walking == ch.ch_state());

            if (ch.remaining_air_jump_quota() < minAirJumpQuota) minAirJumpQuota = ch.remaining_air_jump_quota();

            if (0 == phase) {
                if (0 > clearStep && clearX <= ch.x()) clearStep = step;
            } else if (1 == phase) {
                if (step == 20) {
                    settledY = ch.y();
                    settledOnFloorBeforeJump = (ch.y() <= 0.05f && floorUd == ch.ground_ud() && groundedState);
                }
                if (step >= 21 && ch.y() > maxYAfterJump) maxYAfterJump = ch.y();
            } else {
                if (0 > touchdownStep && npc1Ud == ch.ground_ud()) touchdownStep = step;
                if (0 <= touchdownStep && 0 > groundedOnHeadStep && npc1Ud == ch.ground_ud() && groundedState) {
                    groundedOnHeadStep = step;
                }
                if (0 <= touchdownStep && step >= touchdownStep + 12 && 0 > leftHeadStep && npc1Ud != ch.ground_ud()) {
                    leftHeadStep = step;
                }
            }
        }

        std::ostringstream oss;
        if (0 == phase) {
            phasePassed[phase] = (0 <= clearStep);
            oss << "clearStep=" << clearStep;
        } else if (1 == phase) {
            const float jumpRise = maxYAfterJump - settledY;
            phasePassed[phase] = (settledOnFloorBeforeJump && 1.0f <= jumpRise && 0 == minAirJumpQuota);
            oss << "settledY=" << settledY << ", settledOnFloor=" << settledOnFloorBeforeJump
                << ", jumpRise=" << jumpRise << ", minAirJumpQuota=" << minAirJumpQuota;
        } else {
            const bool landedGrounded = (0 <= groundedOnHeadStep && groundedOnHeadStep <= touchdownStep + 12);
            phasePassed[phase] = (0 <= touchdownStep && landedGrounded && 0 <= leftHeadStep && 0 == minAirJumpQuota);
            oss << "touchdownStep=" << touchdownStep << ", groundedOnHeadStep=" << groundedOnHeadStep
                << ", leftHeadStep=" << leftHeadStep << ", minAirJumpQuota=" << minAirJumpQuota;
        }
        phaseDetail[phase] = oss.str();
        theAllocator->Reset();
        reusedBattle->Clear();
    }

    mutCc->set_collider_density(oldDensity);
    mutPc->set_gravity_y(oldGravityY);
    theAllocator->Reset();
    reusedBattle->Clear();

    for (int phase = 0; phase < 3; phase++) {
        std::cout << "TestCase68/" << phaseNames[phase] << ": " << phaseDetail[phase]
                  << ", RESULT=" << (phasePassed[phase] ? "PASS" : "FAIL") << std::endl;
        if (!phasePassed[phase]) {
            std::cerr << "TestCase68/FAILED phase " << phaseNames[phase] << std::endl;
            exit(1);
        }
    }

    std::cout << "Passed TestCase68: two-NPC sandwich settles on the floor and allows a ground-jump escape, and a lone NPC head lands with fall-stopping without refilling air quotas\n" << std::endl;
    return true;
}

bool runTestCase69(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& inUnusedHulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    /*
    [WALL SLIDE ONTO ANOTHER PLAYER'S HEAD] BladeGirl (player 1, team 1) slides down a right-hand wall in
    "OnWallIdle1" onto BountyHunter (player 2, team 2) standing flush against the wall:
    - Phase A: player 1 holds into the wall for 2 s after "ground_ud" becomes player 2 -> "OnWallIdle1" is kept.
    - Phase B: player 1 releases while player 2 holds into the wall and walks for 2 s -> player 1 stays on player 2's head.
    - Phase C: player 1 holds into the wall again for 2 s -> "OnWallIdle1" is kept again.
    - Phase D: player 1 reverses away from the wall for 3 s -> turns, walks off player 2's head and falls.
    Neither player may jitter ch_state in any phase (no <3-rdf transient blips, no repeated "from->to" transition, <=4 transitions).

    Both local players are fed through the generating "ifdBuffer": "FRONTEND_UpsertSelfCmd" only writes self, so
    player 2's slot (and its confirmed bit, to bypass "regulateCmdBeforeRender" prediction) is filled before "Step".
    */
    const int fps = globalPrimitiveConsts->battle_dynamics_fps();
    const uint64_t p2Ud = APP_CalcPlayerUserData(2);
    const uint64_t cmdRight = 3; // dx = +1, into the wall on the right
    const uint64_t cmdLeft = 4;  // dx = -1, away from the wall

    // Wide enough that holding away from the wall for the full 3 s after landing never walks off the floor's left edge.
    std::vector<float> floorHull = { -400.0f, -4.0f, -400.0f, 0.0f, 24.0f, 0.0f, 24.0f, -4.0f };
    std::vector<float> wallHull = { 24.0f, 0.0f, 24.0f, 120.0f, 28.0f, 120.0f, 28.0f, 0.0f };
    std::vector<std::vector<float>> mapHulls = { floorHull, wallHull };

    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto startRdf = TestHelper::NewPreallocatedRdf(2, 4, 4, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto pchd1 = player1->mutable_chd();
    auto sp1 = chSpecies.bladegirl();
    auto cc1 = characterConfigs[sp1];
    pchd1->set_x(16.0f); // right edge (16 + 8) touches the wall at x = 24
    pchd1->set_y(80.0f);
    pchd1->set_speed(cc1.speed());
    pchd1->set_ch_state(CharacterState::InAirIdle1NoJump);
    pchd1->set_frames_to_recover(0);
    pchd1->set_q_w(1);
    pchd1->set_aiming_q_w(1);
    pchd1->set_hp(cc1.hp());
    pchd1->set_species_id(sp1);
    pchd1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(pchd1->x());
    player1->set_revival_y(pchd1->y());
    player1->set_revival_q_w(1);

    auto player2 = startRdf->mutable_players(1);
    auto pchd2 = player2->mutable_chd();
    auto sp2 = chSpecies.bountyhunter();
    auto cc2 = characterConfigs[sp2];
    pchd2->set_x(16.0f); // standing on the floor, flush against the wall
    pchd2->set_y(0.0f);
    pchd2->set_speed(cc2.speed());
    pchd2->set_ch_state(CharacterState::Idle1);
    pchd2->set_frames_to_recover(0);
    pchd2->set_q_w(1);
    pchd2->set_aiming_q_w(1);
    pchd2->set_hp(cc2.hp());
    pchd2->set_species_id(sp2);
    pchd2->set_bullet_team_id(2);
    player2->set_join_index(2);
    player2->set_revival_x(pchd2->x());
    player2->set_revival_y(pchd2->y());
    player2->set_revival_q_w(1);

    startRdf->set_npc_id_counter(1);
    startRdf->set_npc_count(0);
    startRdf->set_bullet_id_counter(1);
    startRdf->set_pickable_id_counter(1);

    TestHelper::AddHullsToWsReq(initializerMapData, mapHulls, std::vector<bool>(mapHulls.size(), true), std::vector<bool>(mapHulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    reusedBattle->ResetStartRdf(initializerMapData, 1, selfPlayerId, selfCmdAuthKey);

    /*
    Jitter detector for both players, evaluated at the end of each input phase:
    - Blip: a non-final state lasting fewer than 3 rdfs (e.g. a 1-rdf "InAirIdle1NoJump" detour while supported).
    - Oscillation: a repeated directed transition "from -> to" within the same phase (e.g. Walking <-> InAirIdle1NoJump).
    A genuine fall (Walking -> InAirIdle1NoJump -> Walking with a multi-rdf fall) is NOT jitter.
    */
    const int cMinDwellRdfCnt = 3;
    struct ChStateJitterMonitor {
        std::vector<int> states;
        std::vector<int> dwells; // rdfs spent in states[i] before transitioning to states[i+1]
        std::vector<std::pair<int, int>> edges;
        int currentDwell = 0;
        int flaps = 0;
        std::string flapLog;

        void reset(CharacterState initial) {
            states.clear();
            dwells.clear();
            edges.clear();
            states.push_back((int)initial);
            // The phase's initial state continues from the previous phase; only states entered inside this phase
            // can be transient blips when exited.
            currentDwell = cMinDwellRdfCnt;
            flaps = 0;
            flapLog.clear();
        }

        void observe(CharacterState cs, const CharacterDownsync& chd, int rdfId) {
            const int cur = (int)cs;
            if (cur == states.back()) {
                currentDwell++;
                return;
            }
            const int prev = states.back();
            if (currentDwell < cMinDwellRdfCnt) {
                flaps++;
                std::ostringstream oss;
                oss << "\n    BLIP rdf=" << rdfId << " state=" << prev << " lastedOnly=" << currentDwell << " rdf before " << cur
                    << " pos=(" << chd.x() << "," << chd.y() << ") gud=" << chd.ground_ud() << " wud=" << chd.wall_ud();
                flapLog += oss.str();
            }
            for (const auto& e : edges) {
                if (e.first == prev && e.second == cur) {
                    flaps++;
                    std::ostringstream oss;
                    oss << "\n    OSCILLATION rdf=" << rdfId << " repeated " << prev << "->" << cur
                        << " pos=(" << chd.x() << "," << chd.y() << ") gud=" << chd.ground_ud() << " wud=" << chd.wall_ud();
                    flapLog += oss.str();
                    break;
                }
            }
            edges.push_back(std::make_pair(prev, cur));
            dwells.push_back(currentDwell);
            states.push_back(cur);
            currentDwell = 1;
        }

        int transitionCount() const { return (int)edges.size(); }
    } monP1, monP2;

    auto resetMonitors = [&]() {
        RenderFrame* rdf = reusedBattle->rdfBuffer.GetByFrameId(reusedBattle->timerRdfId - 1);
        monP1.reset(rdf->players(0).chd().ch_state());
        monP2.reset(rdf->players(1).chd().ch_state());
    };
    resetMonitors();

    auto stepBoth = [&](uint64_t p1Cmd, uint64_t p2Cmd) {
        int newChaserRdfId = 0;
        if (!FRONTEND_UpsertSelfCmd(reusedBattle, p1Cmd, &newChaserRdfId)) {
            std::cerr << "TestCase69/failed to inject player 1 cmd at timerRdfId=" << reusedBattle->timerRdfId << std::endl;
            exit(1);
        }
        const int genIfdId = BaseBattle::ConvertToGeneratingIfdId(reusedBattle->timerRdfId);
        InputFrameDownsync* genIfd = reusedBattle->ifdBuffer.GetByFrameId(genIfdId);
        if (nullptr == genIfd || 2 > genIfd->input_list_size()) {
            std::cerr << "TestCase69/missing 2-player generating ifd at ifdId=" << genIfdId << std::endl;
            exit(1);
        }
        genIfd->set_input_list(1, p2Cmd);
        genIfd->set_confirmed_list(genIfd->confirmed_list() | BaseBattle::CalcJoinIndexMask(2));
        FRONTEND_Step(reusedBattle);
        RenderFrame* rdf = reusedBattle->rdfBuffer.GetByFrameId(reusedBattle->timerRdfId - 1);
        monP1.observe(rdf->players(0).chd().ch_state(), rdf->players(0).chd(), reusedBattle->timerRdfId - 1);
        monP2.observe(rdf->players(1).chd().ch_state(), rdf->players(1).chd(), reusedBattle->timerRdfId - 1);
    };

    auto readPlayers = [&](const CharacterDownsync*& outP1, const CharacterDownsync*& outP2) {
        RenderFrame* rdf = reusedBattle->rdfBuffer.GetByFrameId(reusedBattle->timerRdfId - 1);
        outP1 = &rdf->players(0).chd();
        outP2 = &rdf->players(1).chd();
    };

    // Phase A: slide down the wall onto player 2's head, then keep holding into the wall for 2 s.
    int landedRdfId = 0;
    for (int i = 0; i < 4 * fps && 0 == landedRdfId; i++) {
        stepBoth(cmdRight, 0);
        const CharacterDownsync *p1, *p2;
        readPlayers(p1, p2);
        if (p2Ud == p1->ground_ud()) landedRdfId = reusedBattle->timerRdfId - 1;
    }
    int phaseAStateViolations = 0, phaseAOffHeadCnt = 0;
    CharacterState phaseAFirstBadState = CharacterState::Idle1;
    for (int i = 0; i < 2 * fps; i++) {
        stepBoth(cmdRight, 0);
        const CharacterDownsync *p1, *p2;
        readPlayers(p1, p2);
        if (CharacterState::OnWallIdle1 != p1->ch_state()) {
            if (0 == phaseAStateViolations) phaseAFirstBadState = p1->ch_state();
            phaseAStateViolations++;
        }
        if (p2Ud != p1->ground_ud()) phaseAOffHeadCnt++;
    }
    std::string jitterSummary[4];
    int totalFlaps = 0, totalTransitions = 0;
    auto captureJitter = [&](int phaseIdx) {
        std::ostringstream oss;
        oss << "p1Trans=" << monP1.transitionCount() << "/flaps=" << monP1.flaps
            << ", p2Trans=" << monP2.transitionCount() << "/flaps=" << monP2.flaps;
        if (0 < monP1.flaps) oss << monP1.flapLog;
        if (0 < monP2.flaps) oss << monP2.flapLog;
        jitterSummary[phaseIdx] = oss.str();
        totalFlaps += (monP1.flaps + monP2.flaps);
        totalTransitions += (monP1.transitionCount() + monP2.transitionCount());
        return (0 == monP1.flaps && 0 == monP2.flaps && 4 >= monP1.transitionCount() && 4 >= monP2.transitionCount());
    };
    bool jitterOk[4] = { false, false, false, false };
    jitterOk[0] = captureJitter(0);

    // Phase B: player 1 releases; player 2 walks into the wall for 2 s.
    resetMonitors();
    float phaseBMinP2X = 1e9f, phaseBMaxP2X = -1e9f, phaseBMinP1Y = 1e9f;
    int phaseBOffHeadCnt = 0;
    for (int i = 0; i < 2 * fps; i++) {
        stepBoth(0, cmdRight);
        const CharacterDownsync *p1, *p2;
        readPlayers(p1, p2);
        if (p2->x() < phaseBMinP2X) phaseBMinP2X = p2->x();
        if (p2->x() > phaseBMaxP2X) phaseBMaxP2X = p2->x();
        if (p1->y() < phaseBMinP1Y) phaseBMinP1Y = p1->y();
        if (p2Ud != p1->ground_ud()) phaseBOffHeadCnt++;
    }
    jitterOk[1] = captureJitter(1);

    // Phase C: player 1 holds into the wall again for 2 s.
    resetMonitors();
    int phaseCStateViolations = 0, phaseCOffHeadCnt = 0;
    CharacterState phaseCFirstBadState = CharacterState::Idle1;
    for (int i = 0; i < 2 * fps; i++) {
        stepBoth(cmdRight, 0);
        const CharacterDownsync *p1, *p2;
        readPlayers(p1, p2);
        if (CharacterState::OnWallIdle1 != p1->ch_state()) {
            if (0 == phaseCStateViolations) phaseCFirstBadState = p1->ch_state();
            phaseCStateViolations++;
        }
        if (p2Ud != p1->ground_ud()) phaseCOffHeadCnt++;
    }
    jitterOk[2] = captureJitter(2);

    // Phase D: player 1 reverses away from the wall for 3 s and must fall from player 2 onto the floor.
    resetMonitors();
    const uint64_t floorUd = 1;
    int leftHeadStep = -1, landedOnFloorStep = -1;
    float minP1Y = 1e9f, finalP1Y = 0.0f, finalP1X = 0.0f;
    int finalP1Hp = 0;
    CharacterState finalP1State = CharacterState::Idle1;
    for (int i = 0; i < 3 * fps; i++) {
        stepBoth(cmdLeft, 0);
        const CharacterDownsync *p1, *p2;
        readPlayers(p1, p2);
        if (p1->y() < minP1Y) minP1Y = p1->y();
        if (0 > leftHeadStep && p2Ud != p1->ground_ud()) leftHeadStep = i;
        if (0 <= leftHeadStep && 0 > landedOnFloorStep && floorUd == p1->ground_ud() && 0.05f >= p1->y()) {
            landedOnFloorStep = i;
        }
        finalP1Y = p1->y();
        finalP1X = p1->x();
        finalP1Hp = p1->hp();
        finalP1State = p1->ch_state();
    }
    jitterOk[3] = captureJitter(3);

    theAllocator->Reset();
    reusedBattle->Clear();

    std::cout << "TestCase69/phaseA: landedRdfId=" << landedRdfId
              << ", stateViolations=" << phaseAStateViolations << " (firstBad=" << (int)phaseAFirstBadState << ")"
              << ", offHeadCnt=" << phaseAOffHeadCnt << ", jitter=[" << jitterSummary[0] << "]" << std::endl;
    std::cout << "TestCase69/phaseB: p2X=[" << phaseBMinP2X << ".." << phaseBMaxP2X << "]"
              << ", minP1Y=" << phaseBMinP1Y << ", offHeadCnt=" << phaseBOffHeadCnt << ", jitter=[" << jitterSummary[1] << "]" << std::endl;
    std::cout << "TestCase69/phaseC: stateViolations=" << phaseCStateViolations << " (firstBad=" << (int)phaseCFirstBadState << ")"
              << ", offHeadCnt=" << phaseCOffHeadCnt << ", jitter=[" << jitterSummary[2] << "]" << std::endl;
    std::cout << "TestCase69/phaseD: leftHeadStep=" << leftHeadStep << ", landedOnFloorStep=" << landedOnFloorStep
              << ", minP1Y=" << minP1Y << ", finalP1=(" << finalP1X << "," << finalP1Y << ") cs=" << (int)finalP1State << " hp=" << finalP1Hp
              << ", jitter=[" << jitterSummary[3] << "]" << std::endl;

    const bool finalGrounded = (CharacterState::Idle1 == finalP1State || CharacterState::Walking == finalP1State);
    bool ok = true;
    ok = ok && (0 != landedRdfId);
    ok = ok && (0 == phaseAStateViolations && 0 == phaseAOffHeadCnt);
    ok = ok && (0 == phaseBOffHeadCnt && 44.0f <= phaseBMinP1Y && 16.5f >= phaseBMaxP2X);
    ok = ok && (0 == phaseCStateViolations && 0 == phaseCOffHeadCnt);
    // Landing from head height briefly penetrates a few units before Baumgarte recovery pushes back out; -5 guards pits, not impact slop.
    ok = ok && (0 <= leftHeadStep && 0 <= landedOnFloorStep && -5.0f <= minP1Y && 0.05f >= finalP1Y && finalGrounded && 0 < finalP1Hp);
    ok = ok && jitterOk[0] && jitterOk[1] && jitterOk[2] && jitterOk[3] && (0 == totalFlaps);
    if (!ok) {
        std::cerr << "TestCase69/FAILED" << std::endl;
        exit(1);
    }

    std::cout << "Passed TestCase69: BladeGirl keeps OnWallIdle1 while holding into the wall on BountyHunter's head, rides BountyHunter's wall walk, falls off when reversing away, with zero ch_state jitter on either player\n" << std::endl;
    return true;
}

/*
[SHELF END CORNER] The shaft is climbed on 4x1-unit shelves (builder: "Shelf_1".."Shelf_12", e.g. "Shelf_6" spans
x in [86,90], top y=15 in map units). The player jumps up, lands hanging on a shelf's end corner and holds the
direction back towards the shelf. The corner contact normal swings between the top face (0, 1) and a diagonal like
(0.99, 0.12): as its dot with the up axis crosses "cDefaultWallDotThreshold" (0.10), the served ground vanishes for a
single rdf and the state flips "Walking" <-> "InAirIdle1NoJump".

One map unit is 16 engine units, so the shelf is 64 x 16 here. "SHELF_*" env vars drive a single run; "SHELF_SWEEP"
runs the grid in one process.
*/
struct ShelfCornerSetup {
    float shelfWidth = 64.0f;
    float shelfThick = 16.0f;
    float startX = -4.0f;
    float startY = 0.0f;
    float startVelX = 0.0f;
    float startVelY = 0.0f;
    bool startInAir = false;
    uint64_t inputCmd = 3; // raw "cmd" bits handed to "FRONTEND_UpsertSelfCmd"; 3 == "dx = +2"
    int maxRdfCnt = 120;
};

struct ShelfCornerResult {
    int firstTouchdownRdfId = 0;
    int airGroundFlipCnt = 0;
    int flapCnt = 0;
    int lastAirRdfId = -1;
    // [CONTINUITY] The two symptoms of resting on a convex corner: the served ground disappearing for a rdf, and a
    // sub-pixel position wobble (consecutive per-rdf deltas changing sign).
    int groundBlinkCnt = 0;
    int posReversalCnt = 0;
    std::string flips;
};

std::string shelfCornerStateName(const CharacterState chState) {
    switch (chState) {
    case Idle1: return "Idle1";
    case Walking: return "Walking";
    case InAirIdle1NoJump: return "InAirIdle1NoJump";
    case InAirIdle1ByJump: return "InAirIdle1ByJump";
    case InAirIdle2ByJump: return "InAirIdle2ByJump";
    case InAirIdle1ByWallJump: return "InAirIdle1ByWallJump";
    case InAirWalking: return "InAirWalking";
    default: break;
    }
    return std::to_string(static_cast<int>(chState));
}

RenderFrame* mockShelfCornerStartRdf(google::protobuf::Arena* theAllocator, const float inStartX, const float inStartY, const float inVelX, const float inVelY, const bool inInAir) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    auto* startRdf = TestHelper::NewPreallocatedRdf(1, 8, 8, theAllocator);
    startRdf->set_id(globalPrimitiveConsts->starting_render_frame_id());
    uint32_t npcIdCounter = 1;
    uint32_t bulletIdCounter = 1;
    uint32_t pickableIdCounter = 1;
    auto characterConfigs = globalConfigConsts->character_configs();

    auto player1 = startRdf->mutable_players(0);
    auto playerCh1 = player1->mutable_chd();
    auto playerCh1Species = chSpecies.bountyhunter();
    auto cc1 = characterConfigs[playerCh1Species];
    playerCh1->set_x(inStartX);
    playerCh1->set_y(inStartY);
    playerCh1->set_speed(cc1.speed());
    playerCh1->set_ch_state(inInAir ? CharacterState::InAirIdle1ByJump : CharacterState::Idle1);
    playerCh1->set_frames_in_ch_state(inInAir ? 20 : 0);
    playerCh1->set_frames_to_recover(0);
    playerCh1->set_q_w(1);
    playerCh1->set_aiming_q_w(1);
    playerCh1->set_vel_x(inVelX);
    playerCh1->set_vel_y(inVelY);
    playerCh1->set_hp(cc1.hp());
    playerCh1->set_species_id(playerCh1Species);
    playerCh1->set_bullet_team_id(1);
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());
    player1->set_revival_q_w(1);

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter - 1);
    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);
    return startRdf;
}

ShelfCornerResult probeShelfCorner(FrontendBattle* reusedBattle, google::protobuf::Arena* theAllocator, const ShelfCornerSetup& setup, const bool verbose) {
    ShelfCornerResult result;
    std::vector<float> shelf = { 0.0f, -setup.shelfThick, 0.0f, 0.0f, setup.shelfWidth, 0.0f, setup.shelfWidth, -setup.shelfThick };
    // floor far below, so falling off the shelf end is visible in the trace instead of an endless fall
    std::vector<float> lowerFloor = { -600.0f, -80.0f, -600.0f, -64.0f, 600.0f, -64.0f, 600.0f, -80.0f };
    std::vector<std::vector<float>> mapHulls = { shelf, lowerFloor };

    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(theAllocator);
    auto startRdf = mockShelfCornerStartRdf(theAllocator, setup.startX, setup.startY, setup.startVelX, setup.startVelY, setup.startInAir);
    // "Shelf_*" barriers are authored with "providesSlipJump = true" (see "DestroyedAvalonBuilder.BuildBarriers"),
    // which puts them behind "lhsChdShouldColliderSlipJumpableByPositionRelation" in "OnContactValidate".
    std::vector<bool> slipJumpFlags = { true, false };
    TestHelper::AddHullsToWsReq(initializerMapData, mapHulls, std::vector<bool>(mapHulls.size(), true), slipJumpFlags);
    initializerMapData->set_allocated_self_parsed_rdf(startRdf);
    reusedBattle->ResetStartRdf(initializerMapData, 1, selfPlayerId, selfCmdAuthKey);

    const int startRdfId = globalPrimitiveConsts->starting_render_frame_id();
    const uint64_t holdCmd = setup.inputCmd;

    std::ostringstream flips;
    int newChaserRdfId = 0;
    int outerTimerRdfId = startRdfId;
    int prevRdfId = startRdfId;
    bool prevIsInAir = setup.startInAir;
    CharacterState prevChState = (setup.startInAir ? InAirIdle1ByJump : Idle1);
    bool havePrevSample = false;
    long prevGroundUd = 0;
    float prevX = 0.0f, prevY = 0.0f, prevDeltaX = 0.0f, prevDeltaY = 0.0f;
    bool prevDeltaValidX = false, prevDeltaValidY = false;

    while (outerTimerRdfId < startRdfId + setup.maxRdfCnt) {
        bool cmdInjected = FRONTEND_UpsertSelfCmd(reusedBattle, holdCmd, &newChaserRdfId);
        if (!cmdInjected) { std::cerr << "TestCaseShelfCorner/Failed to inject cmd" << std::endl; exit(1); }
        FRONTEND_Step(reusedBattle);
        RenderFrame* outerTimerRdf = reusedBattle->rdfBuffer.GetByFrameId(outerTimerRdfId);
        const CharacterDownsync& chd = outerTimerRdf->players(0).chd();
        const bool isInAir = (0 < inAirSet.count(chd.ch_state()));
        if (!isInAir && 0 == result.firstTouchdownRdfId) result.firstTouchdownRdfId = outerTimerRdfId;
        if (verbose) {
            std::cout << "TestCaseShelfCorner/rdf=" << outerTimerRdfId
                      << ", cs=" << shelfCornerStateName(chd.ch_state())
                      << ", pos=(" << chd.x() << ", " << chd.y() << ")"
                      << ", vel=(" << chd.vel_x() << ", " << chd.vel_y() << ")"
                      << ", gud=" << chd.ground_ud()
                      << ", gn=(" << chd.ground_norm_x() << ", " << chd.ground_norm_y() << ")"
                      << ", wud=" << chd.wall_ud() << std::endl;
        }
        // [CONTINUITY] Ground blinks and sub-pixel position reversals, measured separately because they are
        // different failures: a blink is the served ground dropping to 0, a reversal is the body wobbling in place.
        if (havePrevSample) {
            const long curGroundUd = static_cast<long>(chd.ground_ud());
            if (0 != prevGroundUd && 0 == curGroundUd) result.groundBlinkCnt++;
            if (0 != prevGroundUd && 0 != curGroundUd) {
                const float dx = chd.x() - prevX, dy = chd.y() - prevY;
                if (prevDeltaValidX && (dx * prevDeltaX < 0.0f) && 0.002f < std::fabs(dx) && 0.002f < std::fabs(prevDeltaX)) result.posReversalCnt++;
                if (prevDeltaValidY && (dy * prevDeltaY < 0.0f) && 0.002f < std::fabs(dy) && 0.002f < std::fabs(prevDeltaY)) result.posReversalCnt++;
                prevDeltaX = dx;
                prevDeltaY = dy;
                prevDeltaValidX = true;
                prevDeltaValidY = true;
            } else {
                prevDeltaValidX = false;
                prevDeltaValidY = false;
            }
            prevGroundUd = curGroundUd;
        } else {
            prevGroundUd = static_cast<long>(chd.ground_ud());
        }
        prevX = chd.x();
        prevY = chd.y();
        havePrevSample = true;

        if (0 != result.firstTouchdownRdfId && isInAir != prevIsInAir) {
            result.airGroundFlipCnt++;
            flips << "@" << outerTimerRdfId << ":" << shelfCornerStateName(prevChState) << "->" << shelfCornerStateName(chd.ch_state()) << " ";
            if (isInAir) {
                result.lastAirRdfId = outerTimerRdfId;
            } else if (0 <= result.lastAirRdfId && outerTimerRdfId - result.lastAirRdfId <= 6) {
                result.flapCnt++;
                result.lastAirRdfId = -1;
            }
        }
        prevIsInAir = isInAir;
        prevChState = chd.ch_state();
        prevRdfId = outerTimerRdfId;
        outerTimerRdfId++;
    }
    result.flips = flips.str();
    return result;
}

bool runTestCase70(FrontendBattle* reusedBattle, std::vector<std::vector<float>>& inUnusedHulls, int inSingleJoinIndex, google::protobuf::Arena* theAllocator) {
    auto envFloat = [](const char* envName, const float fallback) {
        const char* raw = std::getenv(envName);
        return (nullptr == raw ? fallback : static_cast<float>(std::atof(raw)));
    };
    const bool verbose = (nullptr != std::getenv("SHELF_VERBOSE"));

    if (nullptr != std::getenv("SHELF_SWEEP_CAP")) {
        // [DEV] Find the poses that actually blink while pressing towards the shelf, so the regression scenario is taken
        // from a case that covers the corner reattach instead of one that never loses the ground.
        int cases = 0, blinkCases = 0;
        for (int airI = 0; airI <= 1; airI++) {
        for (int vxI = 0; vxI <= 1; vxI++) {
        for (int xi = 0; xi <= 20; xi++) {
            for (int yi = 0; yi <= 12; yi++) {
                ShelfCornerSetup s;
                s.startInAir = (0 != airI);
                s.startX = 55.0f + 0.5f * xi;
                s.startY = -4.0f + 0.5f * yi;
                s.startVelX = (0 == vxI ? 0.0f : 60.0f);
                s.startVelY = 0.0f;
                s.inputCmd = 4; // press towards the shelf
                s.maxRdfCnt = 40;
                ShelfCornerResult r = probeShelfCorner(reusedBattle, theAllocator, s, false);
                theAllocator->Reset();
                reusedBattle->Clear();
                cases++;
                if (0 < r.groundBlinkCnt) {
                    blinkCases++;
                    std::cout << "SHELF_CAP_BLINK inAir=" << (s.startInAir ? 1 : 0) << " vx=" << s.startVelX
                              << " startX=" << s.startX << " startY=" << s.startY
                              << " blinks=" << r.groundBlinkCnt << " revs=" << r.posReversalCnt
                              << " detail=[" << r.flips << "]" << std::endl;
                }
            }
        }
        }
        }
        std::cout << "SHELF_CAP_SWEEP_DONE cases=" << cases << " blinkingCases=" << blinkCases << std::endl;
        return true;
    }

    if (nullptr != std::getenv("SHELF_SWEEP")) {
        int caseCnt = 0, flappingCaseCnt = 0;
        for (int startI = 0; startI <= 16; startI++) {
            for (int yI = 0; yI <= 6; yI++) {
                for (int vxI = 0; vxI < 3; vxI++) {
                const float startX = -8.0f + 0.25f * startI;
                ShelfCornerSetup setup;
                setup.startInAir = true;
                setup.startX = startX;
                setup.startY = -4.0f + 0.5f * yI;
                setup.startVelX = (0 == vxI ? 0.0f : (1 == vxI ? 20.0f : 60.0f));
                setup.startVelY = 0.0f;
                setup.maxRdfCnt = 120;
                ShelfCornerResult res = probeShelfCorner(reusedBattle, theAllocator, setup, false);
                theAllocator->Reset();
                reusedBattle->Clear();
                caseCnt++;
                if (2 <= res.airGroundFlipCnt) {
                    flappingCaseCnt++;
                    std::cout << "SHELF_FLAP startX=" << startX << " startY=" << setup.startY << " vx=" << setup.startVelX
                              << " flips=" << res.airGroundFlipCnt << " flaps=" << res.flapCnt
                              << " firstTouchdownRdf=" << res.firstTouchdownRdfId
                              << " detail=[" << res.flips << "]" << std::endl;
                }
                }
            }
        }
        std::cout << "SHELF_SWEEP_DONE cases=" << caseCnt << " flappingCases=" << flappingCaseCnt << std::endl;
        return true;
    }

    /*
    Regression case for the "jump onto the edge of a platform" state flap. The shelves in the shaft climb are
    authored with "providesSlipJump = true", and "validateLhsCharacterContact" used to reject any contact with a
    slip-jumpable body whenever the character's "vel_y" was positive -- including the very contact it was standing on.
    On a shelf's end corner the support normal is diagonal, so the game's own velocity reprojection along that normal
    hands the character a small positive "vel_y" every rdf: the contact was then rejected on the next rdf, the served
    ground vanished ("InAirIdle1NoJump"), gravity flipped "vel_y" back to <= 0, the contact was accepted again, and so
    on -- an "Walking" <-> "InAirIdle1NoJump" cycle once per rdf. This case reproduces that pose (a descent onto a
    slip-jumpable shelf's end at -4.75 with a 60 px/s drift) and asserts the cycle is gone.
    */
    ShelfCornerSetup setup;
    setup.startInAir = true;
    setup.startX = -4.75f;
    setup.startY = -3.5f;
    setup.startVelX = 60.0f;
    setup.startVelY = 0.0f;
    setup.maxRdfCnt = 120;
    ShelfCornerResult res = probeShelfCorner(reusedBattle, theAllocator, setup, (nullptr != std::getenv("SHELF_VERBOSE")));
    std::cout << "TestCase70/shelfEndCorner: firstTouchdownRdf=" << res.firstTouchdownRdfId
              << ", airGroundFlips=" << res.airGroundFlipCnt << ", flaps=" << res.flapCnt
              << ", detail=[" << res.flips << "]" << std::endl;

    JPH_ASSERT(0 < res.firstTouchdownRdfId);
    JPH_ASSERT(6 >= res.firstTouchdownRdfId);
    JPH_ASSERT(0 == res.flapCnt);
    // The two remaining flips are the character later walking off the far end of the shelf and landing on the floor.
    JPH_ASSERT(3 >= res.airGroundFlipCnt);

    theAllocator->Reset();
    reusedBattle->Clear();

    /*
    [CONTINUITY] Rest on the shelf's right cap, pressing TOWARDS the shelf: the pose the player reports as "position
    jittering on the top-right corner". The 16px-thick shelf carries an 8px convex radius (clamped to its half
    thickness), so its flat top ends 8px before the AABB side and the last 8px is a curved cap. Supporting a character
    there means serving ground from a rotating normal, which used to blink ("ground_ud" 26 -> 0 -> 26) and wobble
    sub-pixel. The corner reattach keeps it attached while the input presses into the surface.
    */
    ShelfCornerSetup capSetup;
    capSetup.startInAir = false;
    capSetup.startX = 60.0f; // on the curved cap of a 64px-wide shelf, 1px above its surface
    capSetup.startY = 0.0f;
    capSetup.startVelX = 0.0f;
    capSetup.startVelY = 0.0f;
    capSetup.inputCmd = 4; // "dx = -2", i.e. towards the shelf: the player is not leaving
    capSetup.maxRdfCnt = 20; // 138 px/s over a 64px shelf: a longer window walks off the far end and blinks legitimately
    ShelfCornerResult capRes = probeShelfCorner(reusedBattle, theAllocator, capSetup, verbose);
    std::cout << "TestCase70/shelfCapRest: groundBlinkCnt=" << capRes.groundBlinkCnt
              << ", posReversalCnt=" << capRes.posReversalCnt
              << ", detail=[" << capRes.flips << "]" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    JPH_ASSERT(0 == capRes.groundBlinkCnt);
    JPH_ASSERT(6 >= capRes.posReversalCnt);

    /*
    [CONTINUITY] The same cap, pressing AWAY from the shelf: "forceCOM.Dot(cornerNorm) > 0" must veto the reattach, so
    the character walks off the cap and the ground is allowed to disappear. Without this half, a reattach that glues
    unconditionally would also pass the case above.
    */
    ShelfCornerSetup leaveSetup;
    leaveSetup.startInAir = false;
    leaveSetup.startX = 60.0f;
    leaveSetup.startY = 0.0f;
    leaveSetup.startVelX = 0.0f;
    leaveSetup.startVelY = 0.0f;
    leaveSetup.inputCmd = 3; // "dx = +2", i.e. away from the shelf: the player is deliberately leaving
    leaveSetup.maxRdfCnt = 60;
    ShelfCornerResult leaveRes = probeShelfCorner(reusedBattle, theAllocator, leaveSetup, verbose);
    std::cout << "TestCase70/shelfCapLeave: groundBlinkCnt=" << leaveRes.groundBlinkCnt
              << ", posReversalCnt=" << leaveRes.posReversalCnt
              << ", detail=[" << leaveRes.flips << "]" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();

    JPH_ASSERT(1 <= leaveRes.groundBlinkCnt);
    theAllocator->Reset();
    reusedBattle->Clear();

    std::cout << "Passed TestCase70: a character hanging on a slip-jumpable shelf's end corner keeps its ground contact instead of flapping Walking <-> InAirIdle1NoJump" << std::endl;
    theAllocator->Reset();
    reusedBattle->Clear();
    return true;
}
