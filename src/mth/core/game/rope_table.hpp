#pragma once

#include <cstdint>
#include <iterator>

#include "mth/core/ap/ap_ids.hpp"

namespace mth
{

// The shuffled ropes and ladders, by the name hash of each one's spawn point. A row's index is its AP item id minus kRopeItemBase and is shared with the
// apworld, so rows are only ever appended. Each row's comment gives the level and the rope's entity index in it.
//
// Left out: the two Engineer boss ropes, which the game locks itself; the train roof ladder, whose climbable byte the train rewrites; Pinky's carryable
// ladder; and the Septemburg well rope, which a door attaches the player to without asking the rope.
inline constexpr std::uint64_t kRopeNameKeys[] = {
    0xf2c25af2846ae255ull, // astralOrrery 2140
    0xd131d2e9947c40c5ull, // astralOrrery 2443
    0xaf43c3bbb1c8ee0cull, // astralOrrery 2444
    0x9d76db3adad248eeull, // astralOrrery_mirrorHub 842
    0x294a462588374d58ull, // bayou 5654
    0xfd24e6552a1f0baeull, // bayou 5656
    0x857c00de423fc28full, // bayou 5667
    0xfe6a7a72101b1e96ull, // bayou 5827
    0x4ae5809aeb364f97ull, // bayou 5828
    0x48b6c793623b2bb8ull, // bayou 5923
    0xc9dd8676efc53846ull, // bayou_overworld 1551
    0xc4acb4c2c5a24b19ull, // bayou_overworld 1634
    0xd8b6baa97dd7f32full, // boneBeachA 4212
    0x41d4e6ca1d878a9aull, // boneBeachA 4225
    0x2ab1e4f34114e96cull, // boneBeachA 4270
    0x27ccce966a02b08bull, // boneBeachA 4279
    0xe6f13613701c3e18ull, // boneBeachA 4781
    0x0c27d4c7f80cb730ull, // boneBeachA 4976
    0x7509e1cf416c6138ull, // boneBeachB 2085
    0x7a923c2706176e6aull, // boneBeachOverworld 2016
    0xd2959c1d6e6a6142ull, // boneBeachOverworld 2086
    0x6fca50b9b4f17fc8ull, // boneBeachOverworld 2092
    0x3bf19e9e8e2572f1ull, // boneBeachOverworld 2142
    0xf5940bd8b45e82baull, // boneBeachOverworld 2181
    0xc84e8dd9d627c468ull, // boneBeachOverworld 2190
    0x9a24b2b9db96b43dull, // cryptA 589
    0xa4ebc0661198a6efull, // cryptB 454
    0x4548bb302d43e035ull, // cryptB 455
    0x2e8be0ca55897379ull, // cryptB 456
    0x430fb8cf257cfec5ull, // cryptB 458
    0x25691b469c9f57dcull, // cryptB 485
    0x6454143989138822ull, // cryptOverworld 313
    0x451b4fa0ef13727dull, // cryptOverworld 376
    0x215b082d45d8babeull, // cryptOverworld 389
    0x4479c4539bc7a7d2ull, // cryptOverworld 449
    0x5b97e62db47082caull, // fishingHole 577
    0xbfa2ffe1ad1b81ddull, // frozenTrainyardA 169
    0x936ced7a2ea1d505ull, // frozenTrainyardA 170
    0xe537d5ba81c65d7eull, // frozenTrainyardA 199
    0xc02c217dc25a43dbull, // frozenTrainyardA 318
    0x8964a14cd02394d0ull, // frozenTrainyardA 406
    0x8c8d8502cbe1c1e0ull, // frozenTrainyardA 451
    0xf72184aa9857a9afull, // frozenTrainyardB 701
    0xe074388ede59ff68ull, // frozenTrainyardB 702
    0x3c9f66b64cf24c77ull, // frozenTrainyardB 1003
    0xa6c1b8edbf05a0ebull, // frozenTrainyardB 1031
    0x9ce12940e552943bull, // frozenTrainyardB 1068
    0x3c3c0e7b488a14c7ull, // frozenTrainyardB 1070
    0x609fd98355fda8aeull, // frozenTrainyardB 1073
    0xd339faa2d9b33e5dull, // frozenTrainyardB 1076
    0x3090fc06a1ad241full, // frozenTrainyardB 1078
    0x1337b0e05bc7902bull, // frozenTrainyardB 1086
    0xb298fdb74a371423ull, // frozenTrainyardB 1143
    0x594031627dfb8188ull, // hub 1660
    0x46f25d747148f641ull, // hub 1686
    0x18366c3a399f1071ull, // hub 1692
    0x6bb92ae8f126657aull, // hub 1694
    0x0561ebbaacbe6069ull, // hub 1713
    0x26c3ffdc68f1f8e1ull, // hub 1870
    0xc65c6aa9d00c15d2ull, // hub 1883
    0xd61495442476047full, // hub_mansion 94
    0x0a0c816ef7ca7378ull, // hub_overworld_east 629
    0x357da0ab9b43df39ull, // hub_overworld_east 635
    0xdb09da18559bcd16ull, // hub_overworld_east 636
    0xbff49054b0858dd9ull, // hub_overworld_east 637
    0x0f74bf00b0f6381bull, // hub_overworld_east 640
    0x92635b4fd97dea60ull, // hub_overworld_east 641
    0xfb0e0ef74f800cf3ull, // hub_overworld_east 643
    0x2b744c931ed1f3b0ull, // hub_overworld_east 646
    0x5c664a28bc77e7ccull, // hub_overworld_east 647
    0x74dc1c9e1b0895ecull, // hub_overworld_east 698
    0x8b2cfd10da514ecfull, // hub_overworld_east 699
    0x6734f833a83ae292ull, // hub_overworld_east 872
    0x8bc1883f139bb314ull, // hub_overworld_east 881
    0x6f1699653fc8f78bull, // hub_overworld_south 773
    0xab233537f612ab3aull, // hub_overworld_south 778
    0x139626e5a3add846ull, // hub_overworld_south 800
    0xd2f3fd68fa99717full, // introBeach 1955
    0xd1c7ea95dac1d718ull, // introBeach 2048
    0xc03ef3123a0f5b2dull, // introBeach 2130
    0xde25834877ce022aull, // introBeach 2137
    0xdd7c872c9a19b248ull, // introBeach 2139
    0x20e3ec8de9ef7790ull, // introBeach 2152
    0xf818244f1dac120bull, // mansion 1903
    0x61fb39c7ade755c9ull, // mansion 1946
    0x02689e0b5e8a64e7ull, // mansion 2253
    0xcaef5d71e9865fd2ull, // mansion 2254
    0x92f84e1bf5fd42b4ull, // mansion 2259
    0x35b60c493da6b577ull, // mansion 2260
    0x47716bf43341818aull, // septemburgA 766
    0x231096bfbd364e27ull, // septemburgA 807
    0x72feec4005e0182cull, // septemburgB 1045
    0x42cde59499c171ebull, // septemburgB 1056
    0xab43d59b58cfb89aull, // septemburgOverworld 539
    0xc334ba7e54b7acb0ull, // septemburgOverworld 572
    0xc90f3e29787db721ull, // septemburgOverworld 630
    0xbdf239a59f46e7eeull, // septemburgOverworld 637
    0x4bbec68a8e3b960eull, // septemburgOverworld 657
    0xd9a5c8c25ce2973bull, // septemburgSewer 931
};

inline constexpr int kRopeCount = static_cast<int>(std::size(kRopeNameKeys));
static_assert(kRopeCount <= 1000); // the width of the rope item segment

// The row of the rope with this name key, or -1 for a rope that is not shuffled.
[[nodiscard]] inline constexpr int rope_index_for_key(std::uint64_t key) noexcept
{
    for (int i = 0; i < kRopeCount; ++i)
        if (kRopeNameKeys[i] == key)
            return i;
    return -1;
}

} // namespace mth
