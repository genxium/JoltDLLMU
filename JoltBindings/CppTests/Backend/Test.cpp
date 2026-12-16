#include "TestHelper.h"
#include "DebugLog.h"

#include "BackendBattle.h"
#include <chrono>
#include <fstream>
#include <filesystem>

google::protobuf::Arena pbTestCaseDataAllocator;

using namespace jtshared;
using namespace std::filesystem;

const int pbBufferSizeLimit = (1 << 14);
char pbByteBuffer[pbBufferSizeLimit];
char downsyncSnapshotByteBuffer[pbBufferSizeLimit];

RenderFrame* mockStartRdf(google::protobuf::Arena* theAllocator) {
    auto chSpecies = globalPrimitiveConsts->ch_species();
    const int roomCapacity = 2;
    auto startRdf = TestHelper::NewPreallocatedRdf(roomCapacity, 8, 128, theAllocator);
    startRdf->set_id(1);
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
    player1->set_join_index(1);
    player1->set_revival_x(playerCh1->x());
    player1->set_revival_y(playerCh1->y());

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
    player2->set_join_index(2);
    player2->set_revival_x(playerCh2->x());
    player2->set_revival_y(playerCh2->y());

    startRdf->set_npc_id_counter(npcIdCounter);
    startRdf->set_npc_count(npcIdCounter-1);

    startRdf->set_bullet_id_counter(bulletIdCounter);
    startRdf->set_pickable_id_counter(pickableIdCounter);


    return startRdf;
}

void DebugLogCb(const char* message, int color, int size) {
    std::cout << message << std::endl;
}

int forceConfirmedStEvictedCnt = 0, oldLcacIfdId = 0, newLcacIfdId = 0, oldDynamicsRdfId = 0, newDynamicsRdfId = 0;
bool runTestCase1(BackendBattle* reusedBattle, WsReq* initializerMapData) {
    reusedBattle->ResetStartRdf(initializerMapData);
    DownsyncSnapshot* downsyncSnapshotHolder = google::protobuf::Arena::Create<DownsyncSnapshot>(&pbTestCaseDataAllocator);
    int maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;

    auto reqA1 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA1->set_join_index(1);
    auto a1 = reqA1->mutable_upsync_snapshot();
    a1->set_st_ifd_id(0);
    for (int ifdId = 0; ifdId <= 30; ifdId++) {
        a1->add_cmd_list(0);
    }

    long outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    reusedBattle->OnUpsyncSnapshotReceived(reqA1->join_index(), reqA1->upsync_snapshot(), false, true, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(-1 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 31 == reusedBattle->ifdBuffer.Cnt && 0 == outBytesCnt && 0 == forceConfirmedStEvictedCnt);
    
    auto reqA2 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA2->set_join_index(1);
    auto a2 = reqA2->mutable_upsync_snapshot();
    a2->set_st_ifd_id(150);
    for (int ifdId = 150; ifdId <= 170; ifdId++) {
        a2->add_cmd_list(16);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    reusedBattle->OnUpsyncSnapshotReceived(reqA2->join_index(), reqA2->upsync_snapshot(), false, true, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(-1 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 171 == reusedBattle->ifdBuffer.Cnt && 0 == outBytesCnt && 0 == forceConfirmedStEvictedCnt);

    auto reqB1 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqB1->set_join_index(2);
    auto b1 = reqB1->mutable_upsync_snapshot();
    b1->set_st_ifd_id(0);
    for (int ifdId = 0; ifdId <= 100; ifdId++) {
        b1->add_cmd_list(0);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    reusedBattle->OnUpsyncSnapshotReceived(reqB1->join_index(), reqB1->upsync_snapshot(), true, false, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(30 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 171 == reusedBattle->ifdBuffer.Cnt && 0 < outBytesCnt && 0 == forceConfirmedStEvictedCnt);
    downsyncSnapshotHolder->ParseFromArray(downsyncSnapshotByteBuffer, outBytesCnt);
    JPH_ASSERT(0 == downsyncSnapshotHolder->st_ifd_id() && 31 == downsyncSnapshotHolder->ifd_batch_size()); // [0, 30]

    auto reqA3 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA3->set_join_index(1);
    auto a3 = reqA3->mutable_upsync_snapshot();
    a3->set_st_ifd_id(31);
    for (int ifdId = 31; ifdId <= 70; ifdId++) {
        a3->add_cmd_list(128);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    reusedBattle->OnUpsyncSnapshotReceived(reqA3->join_index(), reqA3->upsync_snapshot(), false, true, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(70 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 171 == reusedBattle->ifdBuffer.Cnt && 0 < outBytesCnt && 0 == forceConfirmedStEvictedCnt);
    downsyncSnapshotHolder->ParseFromArray(downsyncSnapshotByteBuffer, outBytesCnt);
    JPH_ASSERT(31 == downsyncSnapshotHolder->st_ifd_id() && 40 == downsyncSnapshotHolder->ifd_batch_size() && !downsyncSnapshotHolder->has_ref_rdf()); // [31, 70]

    auto reqB2 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqB2->set_join_index(2);
    auto b2 = reqB2->mutable_upsync_snapshot();
    b2->set_st_ifd_id(101);
    for (int ifdId = 101; ifdId <= 200; ifdId++) {
        b2->add_cmd_list(0);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    reusedBattle->OnUpsyncSnapshotReceived(reqB2->join_index(), reqB2->upsync_snapshot(), true, false, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(70 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 201 == reusedBattle->ifdBuffer.Cnt && 0 == outBytesCnt && 0 == forceConfirmedStEvictedCnt);

    std::cout << "Passed TestCase1\n" << std::endl;
    reusedBattle->Clear();   
    return true;
}

bool runTestCase2(BackendBattle* reusedBattle, WsReq* initializerMapData) {
    reusedBattle->ResetStartRdf(initializerMapData);
    DownsyncSnapshot* downsyncSnapshotHolder = google::protobuf::Arena::Create<DownsyncSnapshot>(&pbTestCaseDataAllocator);
    int maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;

    auto reqA1 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA1->set_join_index(1);
    auto a1 = reqA1->mutable_upsync_snapshot();
    a1->set_st_ifd_id(0);
    for (int ifdId = 0; ifdId <= 300; ifdId++) {
        a1->add_cmd_list(0);
    }

    long outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    bool upserted = reusedBattle->OnUpsyncSnapshotReceived(reqA1->join_index(), reqA1->upsync_snapshot(), false, true, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(upserted);
    JPH_ASSERT(-1 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 301 == reusedBattle->ifdBuffer.Cnt && 0 == outBytesCnt && 0 == forceConfirmedStEvictedCnt);

    auto reqA2 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA2->set_join_index(1);
    auto a2 = reqA2->mutable_upsync_snapshot();
    a2->set_st_ifd_id(400);
    for (int ifdId = 400; ifdId <= 400; ifdId++) {
        a2->add_cmd_list(16);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    upserted = reusedBattle->OnUpsyncSnapshotReceived(reqA2->join_index(), reqA2->upsync_snapshot(), true, false, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(upserted);
    JPH_ASSERT(-1 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 401 == reusedBattle->ifdBuffer.Cnt && 0 == outBytesCnt && 0 == forceConfirmedStEvictedCnt);
    
    auto reqB1 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqB1->set_join_index(2);
    auto b1 = reqB1->mutable_upsync_snapshot();
    b1->set_st_ifd_id(0);
    for (int ifdId = 0; ifdId <= 512; ifdId++) {
        b1->add_cmd_list(0);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    upserted = reusedBattle->OnUpsyncSnapshotReceived(reqB1->join_index(), reqB1->upsync_snapshot(), true, false, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(upserted);
    JPH_ASSERT(300 == newLcacIfdId && 62 == reusedBattle->ifdBuffer.StFrameId && 513 == reusedBattle->ifdBuffer.EdFrameId && 451 == reusedBattle->ifdBuffer.Cnt && 0 < outBytesCnt);
    JPH_ASSERT(0 == forceConfirmedStEvictedCnt); // i.e. all regularly confirmed and evicted, no force-confirmation occurred
    downsyncSnapshotHolder->ParseFromArray(downsyncSnapshotByteBuffer, outBytesCnt);
    JPH_ASSERT(0 == downsyncSnapshotHolder->st_ifd_id() && 301 == downsyncSnapshotHolder->ifd_batch_size() && !downsyncSnapshotHolder->has_ref_rdf()); // [0, 300]

    auto reqA3 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA3->set_join_index(1);
    auto a3 = reqA3->mutable_upsync_snapshot();
    a3->set_st_ifd_id(401);
    for (int ifdId = 401; ifdId <= 700; ifdId++) {
        a3->add_cmd_list(16);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    upserted = reusedBattle->OnUpsyncSnapshotReceived(reqA3->join_index(), reqA3->upsync_snapshot(), false, true, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(upserted);
    JPH_ASSERT(300 == newLcacIfdId && 250 == reusedBattle->ifdBuffer.StFrameId && 701 == reusedBattle->ifdBuffer.EdFrameId && 451 == reusedBattle->ifdBuffer.Cnt && 0 == outBytesCnt && 0 == forceConfirmedStEvictedCnt); // i.e. as "ifdBuffer.StFrameId" hasn't reached "lcacIfdId" yet, there's no new downsync snapshot 

    auto reqB2 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqB2->set_join_index(2);
    auto b2 = reqB2->mutable_upsync_snapshot();
    b2->set_st_ifd_id(800);
    for (int ifdId = 800; ifdId <= 801; ifdId++) {
        b2->add_cmd_list(0);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    upserted = reusedBattle->OnUpsyncSnapshotReceived(reqB2->join_index(), reqB2->upsync_snapshot(), false, true, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(!upserted);
    JPH_ASSERT(300 == newLcacIfdId && 701 == reusedBattle->ifdBuffer.EdFrameId && 451 == reusedBattle->ifdBuffer.Cnt && 0 == outBytesCnt && 0 == forceConfirmedStEvictedCnt);

    auto reqA4 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA4->set_join_index(1);
    auto a4 = reqA4->mutable_upsync_snapshot();
    a4->set_st_ifd_id(298);
    for (int ifdId = 298; ifdId <= 420; ifdId++) {
        a4->add_cmd_list(32);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    upserted = reusedBattle->OnUpsyncSnapshotReceived(reqA4->join_index(), reqA4->upsync_snapshot(), false, true, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(upserted);
    JPH_ASSERT(512 == newLcacIfdId && 250 == reusedBattle->ifdBuffer.StFrameId && 701 == reusedBattle->ifdBuffer.EdFrameId && 451 == reusedBattle->ifdBuffer.Cnt && 0 < outBytesCnt && 0 == forceConfirmedStEvictedCnt);
    downsyncSnapshotHolder->ParseFromArray(downsyncSnapshotByteBuffer, outBytesCnt);
    JPH_ASSERT(301 == downsyncSnapshotHolder->st_ifd_id() && 212 == downsyncSnapshotHolder->ifd_batch_size()); // [301, 512]

    std::cout << "Passed TestCase2\n" << std::endl;
    reusedBattle->Clear();   
    return true;
}

bool runTestCase3(BackendBattle* reusedBattle, WsReq* initializerMapData) {
    reusedBattle->ResetStartRdf(initializerMapData);
    DownsyncSnapshot* downsyncSnapshotHolder = google::protobuf::Arena::Create<DownsyncSnapshot>(&pbTestCaseDataAllocator);
    int maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;

    auto reqA1 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA1->set_join_index(1);
    auto a1 = reqA1->mutable_upsync_snapshot();
    a1->set_st_ifd_id(0);
    for (int ifdId = 0; ifdId <= 120; ifdId++) {
        a1->add_cmd_list(0);
    }

    long outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    bool upserted = reusedBattle->OnUpsyncSnapshotReceived(reqA1->join_index(), reqA1->upsync_snapshot(), false, true, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(upserted);
    JPH_ASSERT(-1 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 121 == reusedBattle->ifdBuffer.Cnt && 0 == outBytesCnt);
 
    auto reqB1 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqB1->set_join_index(2);
    auto b1 = reqB1->mutable_upsync_snapshot();
    b1->set_st_ifd_id(0);
    for (int ifdId = 0; ifdId <= 120; ifdId++) {
        b1->add_cmd_list(0);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    upserted = reusedBattle->OnUpsyncSnapshotReceived(reqB1->join_index(), reqB1->upsync_snapshot(), true, false, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(upserted);
    JPH_ASSERT(120 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 121 == reusedBattle->ifdBuffer.Cnt && 0 < outBytesCnt); 
    downsyncSnapshotHolder->ParseFromArray(downsyncSnapshotByteBuffer, outBytesCnt);
    JPH_ASSERT(121 == downsyncSnapshotHolder->ifd_batch_size());

    auto reqA2 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA2->set_join_index(1);
    auto a2 = reqA2->mutable_upsync_snapshot();
    a2->set_st_ifd_id(459);
    for (int ifdId = 459; ifdId <= 600; ifdId++) {
        a2->add_cmd_list(16);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    upserted = reusedBattle->OnUpsyncSnapshotReceived(reqA2->join_index(), reqA2->upsync_snapshot(), true, false, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(upserted);
    JPH_ASSERT(149 == newLcacIfdId && 150 == reusedBattle->ifdBuffer.StFrameId && 451 == reusedBattle->ifdBuffer.Cnt && 0 < outBytesCnt);
    downsyncSnapshotHolder->ParseFromArray(downsyncSnapshotByteBuffer, outBytesCnt);
    JPH_ASSERT(29 == downsyncSnapshotHolder->ifd_batch_size()); // [WARNING] There're 29 ifds, i.e. from 121 to 149 forced out of "ifdBuffer.StFrameId"

    std::cout << "Passed TestCase3\n" << std::endl;
    reusedBattle->Clear();   
    return true;
}

bool runTestCase4(BackendBattle* reusedBattle, WsReq* initializerMapData) {
    reusedBattle->ResetStartRdf(initializerMapData);
    DownsyncSnapshot* downsyncSnapshotHolder = google::protobuf::Arena::Create<DownsyncSnapshot>(&pbTestCaseDataAllocator);
    int maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;

    long outBytesCnt = pbBufferSizeLimit;

    auto reqA1 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA1->set_join_index(1);
    auto a1 = reqA1->mutable_upsync_snapshot();
    a1->set_st_ifd_id(459);
    for (int ifdId = 459; ifdId <= 600; ifdId++) {
        a1->add_cmd_list(16);
    }
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    bool upserted = reusedBattle->OnUpsyncSnapshotReceived(reqA1->join_index(), reqA1->upsync_snapshot(), true, false, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(upserted);
    JPH_ASSERT(149 == newLcacIfdId && 150 == reusedBattle->ifdBuffer.StFrameId && 601 == reusedBattle->ifdBuffer.EdFrameId && 451 == reusedBattle->ifdBuffer.Cnt && 0 < outBytesCnt);
    downsyncSnapshotHolder->ParseFromArray(downsyncSnapshotByteBuffer, outBytesCnt);
    JPH_ASSERT(150 == forceConfirmedStEvictedCnt); // "gapCnt == 9" && "otherForceConfirmedStEvictedCnt == 141 == 600-459"
    JPH_ASSERT(forceConfirmedStEvictedCnt == downsyncSnapshotHolder->ifd_batch_size() && 0 == downsyncSnapshotHolder->st_ifd_id()); // [0, 149]

    std::cout << "Passed TestCase4\n" << std::endl;
    reusedBattle->Clear();   
    return true;
}

bool runTestCase5(BackendBattle* reusedBattle, WsReq* initializerMapData) {
    reusedBattle->ResetStartRdf(initializerMapData);
    DownsyncSnapshot* downsyncSnapshotHolder = google::protobuf::Arena::Create<DownsyncSnapshot>(&pbTestCaseDataAllocator);
    int maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;

    long outBytesCnt = pbBufferSizeLimit;

    auto reqA1 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA1->set_join_index(1);
    auto a1 = reqA1->mutable_upsync_snapshot();
    a1->set_st_ifd_id(0);
    for (int ifdId = 0; ifdId <= 2; ifdId++) {
        a1->add_cmd_list(16);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    bool upserted = reusedBattle->OnUpsyncSnapshotReceived(reqA1->join_index(), reqA1->upsync_snapshot(), true, false, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(upserted);
    JPH_ASSERT(-1 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 3 == reusedBattle->ifdBuffer.EdFrameId && 3 == reusedBattle->ifdBuffer.Cnt && 0 == outBytesCnt);

    auto reqB1 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqB1->set_join_index(2);
    auto b1 = reqB1->mutable_upsync_snapshot();
    b1->set_st_ifd_id(0);
    for (int ifdId = 0; ifdId <= 2; ifdId++) {
        b1->add_cmd_list(0);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    upserted = reusedBattle->OnUpsyncSnapshotReceived(reqB1->join_index(), reqB1->upsync_snapshot(), true, false, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(upserted);
    JPH_ASSERT(2 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 3 == reusedBattle->ifdBuffer.EdFrameId && 3 == reusedBattle->ifdBuffer.Cnt && 0 < outBytesCnt);
    downsyncSnapshotHolder->ParseFromArray(downsyncSnapshotByteBuffer, outBytesCnt);
    JPH_ASSERT(3 == downsyncSnapshotHolder->ifd_batch_size() && 0 == downsyncSnapshotHolder->st_ifd_id()); // [0, 2]

    auto reqA2 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA2->set_join_index(1);
    auto a2 = reqA2->mutable_upsync_snapshot();
    a2->set_st_ifd_id(459);
    for (int ifdId = 459; ifdId <= 600; ifdId++) {
        a2->add_cmd_list(16);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    upserted = reusedBattle->OnUpsyncSnapshotReceived(reqA2->join_index(), reqA2->upsync_snapshot(), true, false, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(upserted);
    JPH_ASSERT(149 == newLcacIfdId && 150 == reusedBattle->ifdBuffer.StFrameId && 601 == reusedBattle->ifdBuffer.EdFrameId && 451 == reusedBattle->ifdBuffer.Cnt && 0 < outBytesCnt);
    downsyncSnapshotHolder->ParseFromArray(downsyncSnapshotByteBuffer, outBytesCnt);
    JPH_ASSERT(147 == forceConfirmedStEvictedCnt); // Minus 3 already confirmed "ifd"s [0, 1, 2] compared with TestCase4
    JPH_ASSERT(forceConfirmedStEvictedCnt == downsyncSnapshotHolder->ifd_batch_size() && 3 == downsyncSnapshotHolder->st_ifd_id()); // [3, 149]

    std::cout << "Passed TestCase5\n" << std::endl;
    reusedBattle->Clear();   
    return true;
}

bool runTestCase6(BackendBattle* reusedBattle, WsReq* initializerMapData) {
    reusedBattle->ResetStartRdf(initializerMapData);
    DownsyncSnapshot* downsyncSnapshotHolder = google::protobuf::Arena::Create<DownsyncSnapshot>(&pbTestCaseDataAllocator);
    int maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;

    auto reqA1 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA1->set_join_index(1);
    auto a1 = reqA1->mutable_upsync_snapshot();
    a1->set_st_ifd_id(0);
    for (int ifdId = 0; ifdId <= 30; ifdId++) {
        a1->add_cmd_list(0);
    }

    long outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    reusedBattle->OnUpsyncSnapshotReceived(reqA1->join_index(), reqA1->upsync_snapshot(), false, true, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(-1 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 31 == reusedBattle->ifdBuffer.Cnt && 0 == outBytesCnt && 0 == forceConfirmedStEvictedCnt);
    
    auto reqA2 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA2->set_join_index(1);
    auto a2 = reqA2->mutable_upsync_snapshot();
    a2->set_st_ifd_id(150);
    for (int ifdId = 150; ifdId <= 170; ifdId++) {
        a2->add_cmd_list(16);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    reusedBattle->OnUpsyncSnapshotReceived(reqA2->join_index(), reqA2->upsync_snapshot(), false, true, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(-1 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 171 == reusedBattle->ifdBuffer.Cnt && 0 == outBytesCnt && 0 == forceConfirmedStEvictedCnt);

    auto reqB1 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqB1->set_join_index(2);
    auto b1 = reqB1->mutable_upsync_snapshot();
    b1->set_st_ifd_id(0);
    for (int ifdId = 0; ifdId <= 100; ifdId++) {
        b1->add_cmd_list(0);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    reusedBattle->OnUpsyncSnapshotReceived(reqB1->join_index(), reqB1->upsync_snapshot(), true, false, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(30 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 171 == reusedBattle->ifdBuffer.Cnt && 0 < outBytesCnt && 0 == forceConfirmedStEvictedCnt);
    downsyncSnapshotHolder->ParseFromArray(downsyncSnapshotByteBuffer, outBytesCnt);
    JPH_ASSERT(0 == downsyncSnapshotHolder->st_ifd_id() && 31 == downsyncSnapshotHolder->ifd_batch_size()); // [0, 30]

    auto reqA3 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA3->set_join_index(1);
    auto a3 = reqA3->mutable_upsync_snapshot();
    a3->set_st_ifd_id(31);
    for (int ifdId = 31; ifdId <= 70; ifdId++) {
        a3->add_cmd_list(128);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    reusedBattle->OnUpsyncSnapshotReceived(reqA3->join_index(), reqA3->upsync_snapshot(), false, true, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(70 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 171 == reusedBattle->ifdBuffer.Cnt && 0 < outBytesCnt && 0 == forceConfirmedStEvictedCnt);
    downsyncSnapshotHolder->ParseFromArray(downsyncSnapshotByteBuffer, outBytesCnt);
    JPH_ASSERT(31 == downsyncSnapshotHolder->st_ifd_id() && 40 == downsyncSnapshotHolder->ifd_batch_size() && !downsyncSnapshotHolder->has_ref_rdf()); // [31, 70]

    auto reqB2 = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqB2->set_join_index(2);
    auto b2 = reqB2->mutable_upsync_snapshot();
    b2->set_st_ifd_id(101);
    for (int ifdId = 101; ifdId <= 200; ifdId++) {
        b2->add_cmd_list(0);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    reusedBattle->OnUpsyncSnapshotReceived(reqB2->join_index(), reqB2->upsync_snapshot(), true, false, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);
    JPH_ASSERT(70 == newLcacIfdId && 0 == reusedBattle->ifdBuffer.StFrameId && 201 == reusedBattle->ifdBuffer.Cnt && 0 == outBytesCnt && 0 == forceConfirmedStEvictedCnt);

    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    bool t = reusedBattle->MoveForwardLcacIfdIdAndStep(true, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, downsyncSnapshotByteBuffer, &outBytesCnt);
    JPH_ASSERT(true == t);
    JPH_ASSERT(pbBufferSizeLimit != outBytesCnt);
    JPH_ASSERT(0 < newDynamicsRdfId);

    std::cout << "Passed TestCase6\n" << std::endl;
    reusedBattle->Clear();   
    return true;
}

/*
[F2] "DownsyncSnapshot" never copies: "produceDownsyncSnapshot" borrows the "RenderFrame" and "InputFrameDownsync"
instances out of "rdfBuffer"/"ifdBuffer" via "unsafe_arena_set_allocated_ref_rdf"/"UnsafeArenaAddAllocated", and
"releaseDownsyncSnapshotArenaOwnership" must hand them back WITHOUT deleting. A delete on release would be a double
free against the ring buffers' arena; a missed release would leave the reused holder owning foreign memory.
*/
bool runTestCase7(BackendBattle* reusedBattle, WsReq* initializerMapData) {
    reusedBattle->ResetStartRdf(initializerMapData);
    int maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    bool ok = true;
    auto check = [&ok](const bool cond, const char* what) {
        if (!cond) {
            std::cout << "  FAILED: " << what << std::endl;
            ok = false;
        }
    };

    // One player's batch fills "ifdBuffer" without advancing "lcacIfdId", leaving "dynamicsRdfId" on the start rdf.
    auto req = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    req->set_join_index(1);
    auto reqUpsync = req->mutable_upsync_snapshot();
    reqUpsync->set_st_ifd_id(0);
    for (int ifdId = 0; ifdId <= 30; ifdId++) {
        reqUpsync->add_cmd_list(0);
    }
    long outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    reusedBattle->OnUpsyncSnapshotReceived(req->join_index(), req->upsync_snapshot(), false, true, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);

    const DownsyncSnapshot* holder = reusedBattle->getDownsyncSnapshotHolderForTest();
    check(nullptr != holder, "snapshot holder exists");
    check(!holder->has_ref_rdf(), "public flow left no ref_rdf attached to the reused holder");
    check(0 == holder->ifd_batch_size(), "public flow left an empty ifd_batch on the reused holder");

    const int ifdSt = reusedBattle->ifdBuffer.StFrameId;
    const int ifdEd = ifdSt + 1;
    check(ifdEd <= reusedBattle->ifdBuffer.EdFrameId, "ifdBuffer has a row to borrow");
    InputFrameDownsync* borrowedIfd = reusedBattle->ifdBuffer.GetByFrameId(ifdSt);
    check(nullptr != borrowedIfd, "borrowed ifd exists");

    const int dynRdfId = reusedBattle->dynamicsRdfId;
    const RenderFrame* borrowedRdf = reusedBattle->rdfBuffer.GetByFrameId(dynRdfId);
    check(nullptr != borrowedRdf, "rdfBuffer holds the dynamics rdf");
    const StepResult* borrowedStepResult = reusedBattle->stepResultBuffer.GetByFrameId(dynRdfId);
    check(nullptr != borrowedStepResult, "stepResultBuffer holds the dynamics rdf's step result");

    DownsyncSnapshot* snap = nullptr;
    reusedBattle->produceDownsyncSnapshotForTest(0u, ifdSt, ifdEd, true, &snap);
    check(holder == snap, "produce reuses the single snapshot holder");
    check(snap->has_ref_rdf() && borrowedRdf == &snap->ref_rdf(), "rdf was borrowed, not copied");
    check(1 == snap->ifd_batch_size() && borrowedIfd == &snap->ifd_batch(0), "ifd was borrowed, not copied");
    check(snap->has_ref_step_result() && borrowedStepResult == &snap->ref_step_result(), "step result was borrowed, not copied");

    // A sentinel written AFTER the produce: had "release" deleted the borrowed row, this value would be gone.
    borrowedIfd->set_input_count(0x5A5A);
    const int borrowedRdfId = borrowedRdf->id();
    reusedBattle->releaseDownsyncSnapshotArenaOwnershipForTest(snap);
    check(!snap->has_ref_rdf(), "release detached ref_rdf");
    check(0 == snap->ifd_batch_size(), "release detached the borrowed ifd");
    check(!snap->has_ref_step_result(), "release detached ref_step_result");
    check(0x5A5A == borrowedIfd->input_count(), "borrowed ifd survived the release (no delete)");
    check(borrowedIfd == reusedBattle->ifdBuffer.GetByFrameId(ifdSt), "ifdBuffer still holds that row");
    check(borrowedRdfId == borrowedRdf->id(), "borrowed rdf survived the release (no delete)");
    check(borrowedRdf == reusedBattle->rdfBuffer.GetByFrameId(dynRdfId), "rdfBuffer still holds that rdf");
    check(borrowedStepResult == reusedBattle->stepResultBuffer.GetByFrameId(dynRdfId), "stepResultBuffer still holds that step result (no delete)");

    // The same holder must be immediately reusable, i.e. the previous release left nothing behind.
    DownsyncSnapshot* snap2 = nullptr;
    reusedBattle->produceDownsyncSnapshotForTest(0u, ifdSt, ifdEd, true, &snap2);
    check(holder == snap2 && snap2->has_ref_rdf() && snap2->has_ref_step_result(), "second produce reuses the holder and borrows again");
    reusedBattle->releaseDownsyncSnapshotArenaOwnershipForTest(snap2);
    check(!snap2->has_ref_rdf() && !snap2->has_ref_step_result() && 0 == snap2->ifd_batch_size(), "second release detaches again");
    check(0x5A5A == borrowedIfd->input_count(), "borrowed ifd survived the second release too");

    // [F1] The snapshot must not allocate on the battle-lifetime arena, and "Clear()" must recycle the snapshot
    // arena -- otherwise every match hosted by this room keeps its gap-filled "ifd_batch" messages forever.
    const uint64_t semiPermBefore = reusedBattle->pbSemiPermAllocator.SpaceAllocated();
    for (int round = 0; round < 8; round++) {
        DownsyncSnapshot* roundSnap = nullptr;
        reusedBattle->produceDownsyncSnapshotForTest(0u, ifdSt, ifdEd, true, &roundSnap);
        reusedBattle->releaseDownsyncSnapshotArenaOwnershipForTest(roundSnap);
    }
    const uint64_t semiPermAfter = reusedBattle->pbSemiPermAllocator.SpaceAllocated();
    std::cout << "[TestCase7] pbSemiPermAllocator.SpaceAllocated: " << semiPermBefore << " -> " << semiPermAfter << std::endl;
    check(semiPermBefore == semiPermAfter, "snapshot rounds do not grow the battle-lifetime arena");

    // Grow the snapshot arena through the holder, then prove "Clear()" gives the blocks back to the arena.
    const uint64_t snapArenaBaseline = reusedBattle->getSnapshotArenaSpaceAllocatedForTest();
    DownsyncSnapshot* growHolder = reusedBattle->mutableDownsyncSnapshotHolderForTest();
    for (int i = 0; i < 128; i++) growHolder->add_ifd_batch();
    const uint64_t snapArenaGrown = reusedBattle->getSnapshotArenaSpaceAllocatedForTest();
    check(snapArenaGrown > snapArenaBaseline, "snapshot arena grows with the holder's ifd_batch");
    reusedBattle->Clear();
    const uint64_t snapArenaAfterClear = reusedBattle->getSnapshotArenaSpaceAllocatedForTest();
    std::cout << "[TestCase7] snapshotArena.SpaceAllocated: baseline=" << snapArenaBaseline << ", grown=" << snapArenaGrown << ", afterClear=" << snapArenaAfterClear << std::endl;
    check(snapArenaAfterClear <= 4096ull, "Clear() returns the snapshot arena to a small baseline");
    check(snapArenaAfterClear < snapArenaGrown, "Clear() releases the blocks the holder had grown");

    const DownsyncSnapshot* holderAfterClear = reusedBattle->getDownsyncSnapshotHolderForTest();
    check(nullptr != holderAfterClear, "holder re-created on the snapshot arena by Clear()");
    check(nullptr != holderAfterClear && !holderAfterClear->has_ref_rdf() && 0 == holderAfterClear->ifd_batch_size(), "re-created holder is empty");

    std::cout << (ok ? "Passed TestCase7: snapshot borrow/release keeps ring-buffer objects alive, and the snapshot arena is battle-scoped" : "FAILED TestCase7: snapshot borrow/release contract violated") << std::endl << std::endl;
    return ok;
}

// The authoritative side computes aiming rays too: "BaseBattle::calcAimingRay" is shared by both engines and
// "BackendBattle::ArenaAllocStepResult" preallocates "aiming_rays" like the frontend, so the backend's step results
// (and the snapshot's "ref_step_result") carry the rays a frontend adopts on snatch.
bool runTestCase8(BackendBattle* reusedBattle, WsReq* initializerMapData) {
    reusedBattle->ResetStartRdf(initializerMapData);
    int maxPlayerInputFrontId = 0, minPlayerInputFrontId = 0;
    bool ok = true;
    auto check = [&ok](const bool cond, const char* what) {
        if (!cond) {
            std::cout << "  FAILED: " << what << std::endl;
            ok = false;
        }
    };

    const int startRdfId = reusedBattle->dynamicsRdfId;
    auto reqA = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqA->set_join_index(1);
    auto a = reqA->mutable_upsync_snapshot();
    a->set_st_ifd_id(0);
    for (int ifdId = 0; ifdId <= 150; ifdId++) {
        a->add_cmd_list(32); // BtnB hold (BountyHunter charges past btn_b_holding_rdf_cnt_threshold_2 = 90)
    }
    long outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    reusedBattle->OnUpsyncSnapshotReceived(reqA->join_index(), reqA->upsync_snapshot(), false, true, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);

    auto reqB = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    reqB->set_join_index(2);
    auto b = reqB->mutable_upsync_snapshot();
    b->set_st_ifd_id(0);
    for (int ifdId = 0; ifdId <= 150; ifdId++) {
        b->add_cmd_list(0);
    }
    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    reusedBattle->OnUpsyncSnapshotReceived(reqB->join_index(), reqB->upsync_snapshot(), true, false, downsyncSnapshotByteBuffer, &outBytesCnt, &forceConfirmedStEvictedCnt, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, &maxPlayerInputFrontId, &minPlayerInputFrontId);

    outBytesCnt = pbBufferSizeLimit;
    memset(downsyncSnapshotByteBuffer, 0, sizeof(downsyncSnapshotByteBuffer));
    bool stepped = reusedBattle->MoveForwardLcacIfdIdAndStep(true, &oldLcacIfdId, &newLcacIfdId, &oldDynamicsRdfId, &newDynamicsRdfId, downsyncSnapshotByteBuffer, &outBytesCnt);
    check(stepped, "MoveForwardLcacIfdIdAndStep advances dynamicsRdfId");

    const int endRdfId = reusedBattle->dynamicsRdfId;
    check(globalPrimitiveConsts->btn_b_holding_rdf_cnt_threshold_2() < endRdfId - startRdfId, "stepped past the BtnB charge threshold");
    const RenderFrame* endRdf = reusedBattle->rdfBuffer.GetByFrameId(endRdfId);
    check(nullptr != endRdf && globalPrimitiveConsts->btn_b_holding_rdf_cnt_threshold_2() < endRdf->players(0).chd().btn_b_holding_rdf_cnt(), "player 1 charged BtnB on backend");

    bool sawStepResult = false;
    bool sawAimingRay = false;
    const int preallocAimingRaySlots = globalPrimitiveConsts->default_prealloc_bullet_capacity();
    for (int fid = startRdfId + 1; fid <= endRdfId; ++fid) {
        const StepResult* sr = reusedBattle->stepResultBuffer.GetByFrameId(fid);
        if (nullptr == sr) continue;
        sawStepResult = true;
        if (preallocAimingRaySlots != sr->aiming_rays_size()) {
            check(false, "backend step result preallocates aiming_rays slots");
            break;
        }
        if (sr->aiming_ray_count() > static_cast<uint32_t>(preallocAimingRaySlots)) {
            check(false, "backend aiming_ray_count stays within the preallocated slots");
            break;
        }
        if (0 < sr->aiming_ray_count()) sawAimingRay = true;
    }
    check(sawStepResult, "backend produced step results");
    check(sawAimingRay, "backend computed the BtnB charging aiming ray");

    DownsyncSnapshot* snap = nullptr;
    const int ifdSt = reusedBattle->ifdBuffer.StFrameId;
    reusedBattle->produceDownsyncSnapshotForTest(0u, ifdSt, ifdSt + 1, true, &snap);
    check(snap->has_ref_step_result() && preallocAimingRaySlots == snap->ref_step_result().aiming_rays_size(), "snapshot ref_step_result carries the preallocated aiming_rays slots");
    check(snap->ref_step_result().aiming_ray_count() <= static_cast<uint32_t>(preallocAimingRaySlots), "snapshot ref_step_result aiming_ray_count stays within the preallocated slots");
    reusedBattle->releaseDownsyncSnapshotArenaOwnershipForTest(snap);

    std::cout << (ok ? "Passed TestCase8: backend computes aiming rays and replicates them in the snapshot's ref_step_result" : "FAILED TestCase8: backend aiming-ray contract violated") << std::endl << std::endl;
    reusedBattle->Clear();
    return ok;
}

// Program entry point
int main(int argc, char** argv)
{
#ifndef NDEBUG
    std::cout << "Starting in debug mode" << std::endl;
#else
    std::cout << "Starting in release" << std::endl;
#endif
    path exePath(argv[0]);

    // Get the parent path (the directory containing the executable)
    path executableFolder = exePath.parent_path();
    std::ifstream primitiveConstsFin(executableFolder.string() + "/PrimitiveConsts.pb", std::ios::in | std::ios::binary);
    if (!primitiveConstsFin.is_open()) {
        std::cerr << "Failed to open PrimitiveConsts.pb" << std::endl;
        exit(1);
    }
    memset(pbByteBuffer, 0, sizeof(pbByteBuffer));
    primitiveConstsFin.read(pbByteBuffer, pbBufferSizeLimit);
    size_t bytesRead = primitiveConstsFin.gcount(); // Get actual bytes read
    PrimitiveConsts_Init(pbByteBuffer, bytesRead);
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
    primitiveConstsFin.close();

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
        200, 0,
        200, 1000,
        100, 1000,
        100, 0
    };

    std::vector<std::vector<float>> hulls = {hull1, hull2, hull3};
    JPH_Init(10*1024*1024);
    std::cout << "Initiated" << std::endl;
    
    RegisterDebugCallback(DebugLogCb);

    BackendBattle* battle = static_cast<BackendBattle*>(BACKEND_CreateBattle(2));
    std::cout << "Created battle = " << battle << std::endl;

    auto startRdf = mockStartRdf(&pbTestCaseDataAllocator);
    WsReq* initializerMapData = google::protobuf::Arena::Create<WsReq>(&pbTestCaseDataAllocator);
    TestHelper::AddHullsToWsReq(initializerMapData, hulls, std::vector<bool>(hulls.size(), true), std::vector<bool>(hulls.size(), false));
    initializerMapData->set_allocated_self_parsed_rdf(startRdf); // "initializerMapData" will own "startRdf" and deallocate it implicitly
    google::protobuf::Arena* arenaToVerify = initializerMapData->GetArena();
    JPH_ASSERT(arenaToVerify == &pbTestCaseDataAllocator);

    /*
    [WARNING] Every "runTestCaseX" prints "Passed"/"FAILED TestCaseN" and returns "ok"; ignoring the returns made a
    failing case look like a passing run (exit code 0). Collect them and exit non-zero if any case failed.
    */
    bool allPassed = true;
    allPassed = runTestCase1(battle, initializerMapData) && allPassed;
    allPassed = runTestCase2(battle, initializerMapData) && allPassed;
    allPassed = runTestCase3(battle, initializerMapData) && allPassed;
    allPassed = runTestCase4(battle, initializerMapData) && allPassed;
    allPassed = runTestCase5(battle, initializerMapData) && allPassed;
    allPassed = runTestCase6(battle, initializerMapData) && allPassed;
    allPassed = runTestCase7(battle, initializerMapData) && allPassed;
    allPassed = runTestCase8(battle, initializerMapData) && allPassed;
    if (!allPassed) {
        std::cerr << "Aborting: at least one Backend test case FAILED" << std::endl;
    }
    
    initializerMapData->Clear();
    pbTestCaseDataAllocator.Reset();

    // clean up
    // [REMINDER] "startRdf" will be automatically deallocated by the destructor of "wsReq"
    bool destroyRes = APP_DestroyBattle(battle);
    std::cout << "APP_DestroyBattle result=" << destroyRes << std::endl;
    
    JPH_Shutdown();
    return allPassed ? 0 : 1;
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
