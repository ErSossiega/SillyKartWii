#include <kamek.hpp>
#include <core/RK/RKSystem.hpp>
#include <MarioKartWii/Scene/GameScene.hpp>

namespace Pulsar {
namespace Race {

kmWrite32(0x80541a70, 0x4e800020);

static EGG::ExpHeap* GetRaceMEM2(MEM::HeapHandle heap) {
    const EGG::SceneManager* mgr = RKSystem::mInstance.sceneManager;
    if(mgr == nullptr || mgr->currentScene == nullptr || mgr->currentScene->id != SCENE_ID_RACE) return nullptr;
    const ExpHeapGroup& heaps = static_cast<const GameScene*>(mgr->currentScene)->structsHeaps;
    if(heaps.heaps[0] == nullptr || heaps.heaps[0]->rvlHeap != heap) return nullptr;
    return heaps.heaps[1];
}

static void* AllocRaceObject(EGG::Heap& heap, u32 size, s32 alignment) {
    void* (EGG::Heap::*alloc)(u32, s32) = &EGG::Heap::alloc;
    void* block = (heap.*alloc)(size, alignment);
    if(block != nullptr) return block;
    EGG::ExpHeap* mem2 = GetRaceMEM2(heap.rvlHeap);
    if(mem2 == nullptr || (mem2->dameFlag & 1)) return nullptr;
    return mem2->alloc(size, alignment);
}
kmCall(0x802299f8, AllocRaceObject);

static void* NewInRaceHeap(u32 size, s32 alignment, EGG::Heap* heap) {
    void* block = EGG::Heap::alloc(size, alignment, heap);
    if(block != nullptr || heap == nullptr) return block;
    EGG::ExpHeap* mem2 = GetRaceMEM2(heap->rvlHeap);
    return mem2 != nullptr && !(mem2->dameFlag & 1) ? EGG::Heap::alloc(size, alignment, mem2) : nullptr;
}
kmBranch(0x80229dec, NewInRaceHeap);
kmBranch(0x80229e10, NewInRaceHeap);

static void* AllocRaceLayout(MEM::HeapHandle heap, u32 size, s32 alignment) {
    void* block = MEM::AllocFromExpHeapEx(heap, size, alignment);
    if(block != nullptr) return block;
    EGG::ExpHeap* mem2 = GetRaceMEM2(heap);
    return mem2 != nullptr ? MEM::AllocFromExpHeapEx(mem2->rvlHeap, size, alignment) : nullptr;
}
kmBranch(0x80199b64, AllocRaceLayout);

static void FreeRaceLayout(MEM::HeapHandle heap, void* block) {
    if(reinterpret_cast<u32>(block) >= 0x90000000 && reinterpret_cast<u32>(heap) < 0x90000000) EGG::Heap::free(block, nullptr);
    else MEM::FreeToExpHeap(heap, block);
}
kmBranch(0x80199b6c, FreeRaceLayout);

}
}
