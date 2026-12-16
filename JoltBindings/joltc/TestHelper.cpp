#include "TestHelper.h"
#include "BaseBattle.h"

#include <algorithm>

RenderFrame* TestHelper::NewPreallocatedRdf(int roomCapacity, int preallocNpcCount, int preallocBulletCount, google::protobuf::Arena* theAllocator) {
    /*
    [WARNING] Use the engine's own frame allocation so the test start rdf is preallocated exactly like the ring frames:
    "ArenaAllocRdf" adds npcs/bullets/pickables/dynamic_traps/triggers at the "*_prealloc_*_capacity()" constants and
    provisions every character/trap slot's nested arrays. Keep the caller's request as the *minimum* (a test may ask for
    more than the engine constants; a test must never ask for fewer, or a legal spawn would have no preallocated slot).
    */
    RenderFrame* ret = BaseBattle::ArenaAllocRdf(theAllocator);
    ret->set_id(globalPrimitiveConsts->terminating_render_frame_id());
    ret->set_bullet_id_counter(0);

    for (int i = 0; i < roomCapacity; i++) {
        auto single = ret->add_players();
        single->set_join_index(globalPrimitiveConsts->magic_join_index_invalid());
        BaseBattle::provisionPreallocatedCharacterDownsync(single->mutable_chd());
    }

    while (ret->npcs_size() < preallocNpcCount) {
        auto single = ret->add_npcs();
        single->set_id(globalPrimitiveConsts->terminating_character_id());
        BaseBattle::provisionPreallocatedCharacterDownsync(single->mutable_chd());
    }

    while (ret->bullets_size() < preallocBulletCount) {
        auto single = ret->add_bullets();
        single->set_id(globalPrimitiveConsts->terminating_bullet_id());
        single->set_bl_state(BulletState::StartUp);
    }

    return ret;
}