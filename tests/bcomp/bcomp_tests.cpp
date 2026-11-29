// Tests for core/bcomp (bounded composition ranking). Evidence label: unit tests only (local sanitizer runs are reported separately from CI; see docs/bcomp.md).
// Oracles in this file do not use the library: a naive-sum count table per m (no sliding window), Pascal's triangle for m = 64, and a plain odometer enumeration with explicit
// feasibility bounds. The goldens (FNV-1a 64 digests, tallies, the carry histogram) come from tools/bcomp_ref.py, which uses closed-form counts and its own enumerator.
#include <catch2/catch_test_macros.hpp>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <set>
#include <vector>
#include "bcomp.h"
using namespace lumora::bcomp;
namespace {
using u8 = std::uint8_t;
using u32 = std::uint32_t;
using u64 = std::uint64_t;
constexpr u64 kFnv0 = 0xcbf29ce484222325ULL;
constexpr u64 kFnvP = 0x100000001b3ULL;
constexpr u32 kLimB = 2000u;     // walk extent B: 1 <= count <= kLimB
constexpr u32 kStepB = 32u;      // B round trips at index 0, count - 1 and every 32nd index
constexpr u32 kNC = 6u;          // extent C: ranks per triple
constexpr u32 kNDRanks = 20000u; // extent D: ranks per triple
struct Gold { u64 a, b, c; u32 pos, zero, btri, bcomp, brt, ctri, crej; };
const Gold kGold[65] = {
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0x19dd4f4f7ab037a4ULL, 0xdfb7adfb7ce83e24ULL, 0xcbf29ce484222325ULL, 65, 4160, 65, 65, 65, 0, 0},  // m 1
  {0x463c91384386026eULL, 0x5681e4bec8df151eULL, 0xd162d20915041245ULL, 1089, 3136, 339, 91404, 3307, 750, 1},  // m 2
  {0xbe466b09b45e6a26ULL, 0x8db3cab7d752828eULL, 0x59e8b56bc37c62acULL, 1430, 2795, 328, 93073, 3347, 1102, 0},  // m 3
  {0xc657552d4e0a4b09ULL, 0x90b784a33a34069dULL, 0xeccfebdac7ff67bbULL, 1601, 2624, 328, 97999, 3510, 1273, 0},  // m 4
  {0x5000acc91b990e01ULL, 0x59a160dcc0b4bd74ULL, 0xed101ac844b73946ULL, 1703, 2522, 332, 104845, 3730, 1371, 0},  // m 5
  {0x17d09189e6a99573ULL, 0xd12c8b9ad64f0ec6ULL, 0x861fc0dd6200085cULL, 1771, 2454, 329, 95990, 3453, 1442, 0},  // m 6
  {0x0177d3de31e67ffeULL, 0x07d46bd7e3ef7289ULL, 0x16592758334bbe07ULL, 1820, 2405, 336, 104699, 3732, 1484, 0},  // m 7
  {0x08953cb819401a47ULL, 0x70831e17e4a96a50ULL, 0xb9e8714ddfe4c0f7ULL, 1857, 2368, 337, 102652, 3666, 1520, 0},  // m 8
  {0x3c6587b95fdd56b3ULL, 0x9894ab36ba7f9cefULL, 0x68f55b64b3133c6aULL, 1885, 2340, 338, 99621, 3579, 1547, 0},  // m 9
  {0xebe85349aef85e64ULL, 0x0408d04be012f3d8ULL, 0x41a7654f7f5586a7ULL, 1907, 2318, 340, 98917, 3555, 1567, 0},  // m 10
  {0x0e0d9d743c07bbd4ULL, 0x680e45e6eac43b75ULL, 0x1d9338341a171010ULL, 1926, 2299, 346, 101414, 3649, 1580, 0},  // m 11
  {0x2478013a94d6349cULL, 0xf138ca38cc453d72ULL, 0xedc5ef3182304831ULL, 1941, 2284, 350, 106271, 3804, 1591, 0},  // m 12
  {0x30488b8d524b4783ULL, 0x561681db064ff557ULL, 0x79c6a13db301abedULL, 1955, 2270, 358, 113313, 4036, 1597, 0},  // m 13
  {0xbcdad25abcc3e03cULL, 0xb4dae5e10986dd3fULL, 0x4673727706b9014fULL, 1965, 2260, 363, 123492, 4362, 1602, 0},  // m 14
  {0x0547843353681858ULL, 0x4fdb71d1bb673c00ULL, 0xab981a9520990e88ULL, 1975, 2250, 359, 114126, 4063, 1616, 1},  // m 15
  {0x26583c87a209af8bULL, 0xf4e810c71bb8f556ULL, 0x2be9203473c7a4f2ULL, 1985, 2240, 361, 108774, 3899, 1624, 0},  // m 16
  {0x70836b87fef44cd2ULL, 0x4fdb07486e571b03ULL, 0x5ce6e97c68855f9cULL, 1991, 2234, 361, 106110, 3813, 1630, 0},  // m 17
  {0xaf67342b9cf15c25ULL, 0x4a2f8deb449e9a31ULL, 0x484f677bbba218d2ULL, 1997, 2228, 363, 107050, 3847, 1634, 0},  // m 18
  {0x5d03cb1c243d4688ULL, 0x9c26561ab16fb523ULL, 0x35d507375ccc11eaULL, 2003, 2222, 365, 107240, 3852, 1638, 0},  // m 19
  {0xe668d5adff13d70bULL, 0x52fad6313986c5b8ULL, 0x05a431f7d54d304eULL, 2009, 2216, 365, 101974, 3692, 1644, 0},  // m 20
  {0xe16621a1b52bb034ULL, 0x2a708c8d3c41229dULL, 0xb94326252b82a98eULL, 2015, 2210, 367, 98306, 3579, 1648, 1},  // m 21
  {0x503e428deb0442afULL, 0x0b55ffef6dbe233dULL, 0x959c4c846225e620ULL, 2019, 2206, 370, 97962, 3570, 1649, 2},  // m 22
  {0x8c63c3f019401a73ULL, 0xc2a37f6dbea54c6bULL, 0x975777803932d171ULL, 2022, 2203, 373, 99496, 3621, 1649, 0},  // m 23
  {0xc94a0b558a589076ULL, 0x875af4cb9a832b08ULL, 0xa3c62495f13c7ec8ULL, 2025, 2200, 376, 101116, 3677, 1649, 1},  // m 24
  {0x52f3e14bed6f3f18ULL, 0xb86ea26cbcd6315fULL, 0xa44989bd15aa0b2bULL, 2028, 2197, 379, 102801, 3732, 1649, 1},  // m 25
  {0x477da9591dec3e57ULL, 0x82e9d7651d3fcb78ULL, 0x918df39db0665f8eULL, 2031, 2194, 382, 104530, 3786, 1649, 1},  // m 26
  {0xa9f967ba089de148ULL, 0x032a3e18430760a0ULL, 0x09ed5b979f48e729ULL, 2034, 2191, 385, 106282, 3845, 1649, 0},  // m 27
  {0x449abc07585aa16eULL, 0xd75d392189813eadULL, 0xb5f8bbf2f5ca7bb6ULL, 2037, 2188, 388, 108036, 3905, 1649, 0},  // m 28
  {0x4197122a333a6bd5ULL, 0x58e32c7681393884ULL, 0xcd8360e38836be0dULL, 2040, 2185, 391, 109771, 3961, 1649, 0},  // m 29
  {0xc867b0cb6dcb4b5fULL, 0x1a92221bca5d5bbdULL, 0x6cdb2ef9aacd0a7eULL, 2043, 2182, 394, 111466, 4016, 1649, 0},  // m 30
  {0x8585e890a1d1e641ULL, 0x1f8a069b2de2c723ULL, 0x7f182e489caffbc3ULL, 2046, 2179, 397, 113100, 4069, 1649, 0},  // m 31
  {0x958ba7cbac27b28eULL, 0x2948131737742b7cULL, 0x2819366d00c6fe20ULL, 2049, 2176, 400, 114652, 4123, 1649, 0},  // m 32
  {0x68b600e1e2c6f04eULL, 0x45247ed67a70e0c5ULL, 0x1c82ff5ac70ecb59ULL, 2050, 2175, 401, 116110, 4166, 1649, 0},  // m 33
  {0x1b6d3dfc3730097aULL, 0x84ded88b0237327fULL, 0x1867ecc0c2891adcULL, 2051, 2174, 402, 117476, 4210, 1649, 0},  // m 34
  {0x3fe537e41623b3dcULL, 0x34011dc8f38ff3efULL, 0x748f6f7aa8b6e4edULL, 2052, 2173, 403, 118753, 4252, 1649, 0},  // m 35
  {0xf8f519ecf286ed71ULL, 0x7926728d127dcb05ULL, 0x2ab0773d625372c2ULL, 2053, 2172, 404, 119944, 4291, 1649, 1},  // m 36
  {0xfe9f60ad5e1d7917ULL, 0x305d9feb17daeeb6ULL, 0x545a91892c67cabbULL, 2054, 2171, 405, 121052, 4326, 1649, 0},  // m 37
  {0x48019aa6580bea18ULL, 0x96a5a6d032dbfb42ULL, 0x059b03826397f09eULL, 2055, 2170, 406, 122080, 4359, 1649, 0},  // m 38
  {0x71c72d66a6078940ULL, 0x2482c295e3a973ecULL, 0x3ef39e9ce5fb404fULL, 2056, 2169, 407, 123031, 4392, 1649, 0},  // m 39
  {0x80be79d534c5a0f0ULL, 0xc0a6e514d71ecbf0ULL, 0x51384524dcfc306cULL, 2057, 2168, 408, 123908, 4419, 1649, 0},  // m 40
  {0x6114d1bd6576f34dULL, 0xa170dcfaede828d9ULL, 0x7b14994f07e4bd43ULL, 2058, 2167, 409, 124714, 4448, 1649, 0},  // m 41
  {0xa3554dc85b32b949ULL, 0xc308196d6312b277ULL, 0xe07494ce2b64cdd4ULL, 2059, 2166, 410, 125452, 4470, 1649, 0},  // m 42
  {0x2784ac552053662dULL, 0xb5213829bf6cbaa3ULL, 0x4e23ed3c8fcfe021ULL, 2060, 2165, 411, 126125, 4496, 1649, 0},  // m 43
  {0x89df3f0c09a29e89ULL, 0xa06852abf9e73a49ULL, 0xb8d7f27c526ebe22ULL, 2061, 2164, 412, 126736, 4513, 1649, 0},  // m 44
  {0x8d9f01f952755542ULL, 0x08e343a57c81e67aULL, 0xa0a80b1e4f313d85ULL, 2062, 2163, 413, 127288, 4533, 1649, 1},  // m 45
  {0x9744c20a6c6bb401ULL, 0xb7e74d105c50cda2ULL, 0x2a142ecb9452a266ULL, 2063, 2162, 414, 127784, 4550, 1649, 1},  // m 46
  {0xad583eb12cefcf85ULL, 0x8c777afa8da57c18ULL, 0x23ab002fc10fa8b5ULL, 2064, 2161, 415, 128227, 4565, 1649, 1},  // m 47
  {0x38ad0e2bd6b5882aULL, 0x040ab33d7ee10334ULL, 0xbec798b35217a438ULL, 2065, 2160, 416, 128620, 4582, 1649, 0},  // m 48
  {0x93ab4f2c3232b8d8ULL, 0x4f055a0cb5b7acc5ULL, 0x44de2c94ddfcb4d3ULL, 2066, 2159, 417, 128966, 4593, 1649, 0},  // m 49
  {0x49b68dbb7d026cbaULL, 0x929df157b323162fULL, 0x2f5700eb19e46f6cULL, 2067, 2158, 418, 129268, 4601, 1649, 0},  // m 50
  {0x37aeac0e3a2f4b13ULL, 0x18e295af7f54224fULL, 0x72647bc42c784ae3ULL, 2068, 2157, 419, 129529, 4608, 1649, 0},  // m 51
  {0xc07f2adfde9d805aULL, 0xa1fbc44e9b372eedULL, 0x8c9eb3877fc0a06aULL, 2069, 2156, 420, 129752, 4617, 1649, 0},  // m 52
  {0x88a45c25b55d3878ULL, 0x0dab40ac48985986ULL, 0x61c53b4a415f299dULL, 2070, 2155, 421, 129940, 4624, 1649, 0},  // m 53
  {0xd2e329758e22934eULL, 0x9c4bef39fd80e1f2ULL, 0x2dd1d1f028211600ULL, 2071, 2154, 422, 130096, 4629, 1649, 0},  // m 54
  {0xc91259b25737dbafULL, 0xbb50281c815c158cULL, 0x6591b097c8758229ULL, 2072, 2153, 423, 130223, 4634, 1649, 1},  // m 55
  {0x1757a18ff01127bdULL, 0x7806df57827dd2f8ULL, 0x9181646bf7ba5206ULL, 2073, 2152, 424, 130324, 4638, 1649, 0},  // m 56
  {0xd8a2f2a4d9371adaULL, 0x7bc3df3fc39ae479ULL, 0xe9c4e4a4ed0ec72bULL, 2074, 2151, 425, 130402, 4640, 1649, 0},  // m 57
  {0xf1aa5349fe01827bULL, 0x63b3548fc92ae607ULL, 0x6c6fec54450e72bcULL, 2075, 2150, 426, 130460, 4643, 1649, 1},  // m 58
  {0x48cb90aaddfdabb4ULL, 0xcdd30564fc4a20d3ULL, 0x49da80deb58e92f1ULL, 2076, 2149, 427, 130501, 4645, 1649, 0},  // m 59
  {0x34f55f2cfea9ddfcULL, 0x2432fbc704077e11ULL, 0x5b422561e93d686cULL, 2077, 2148, 428, 130528, 4646, 1649, 1},  // m 60
  {0x3ed10f2dff2523beULL, 0x0028a64edda792eaULL, 0x427082519622a43fULL, 2078, 2147, 429, 130544, 4648, 1649, 0},  // m 61
  {0x2eb2c97049371844ULL, 0x8db44c920de37b22ULL, 0xfe3f3081334b40eaULL, 2079, 2146, 430, 130552, 4649, 1649, 1},  // m 62
  {0x15eda66334ff6dafULL, 0x8f0f80aab1fff028ULL, 0xe752de28737fe85bULL, 2080, 2145, 431, 130555, 4650, 1649, 0},  // m 63
  {0x45e5a1a214241c9eULL, 0x7c61d6bc8db5d9acULL, 0x6768e4b4857bd7c6ULL, 2081, 2144, 432, 130556, 4651, 1649, 0},  // m 64
};
constexpr u32 kGroups[7][2] = {{1, 12}, {13, 22}, {23, 32}, {33, 41}, {42, 50}, {51, 59}, {60, 64}};
const u32 kHist[7][64] = {
  {8245, 28738, 89105, 107325, 84258, 65045, 49633, 38705, 34179, 31955, 31397, 28149, 21200, 21242, 20663, 19529, 18872, 17772, 16190, 14087, 11426, 11201, 10934, 11063, 11168, 11249, 11306, 11339, 11348, 11333, 11294, 11231, 11146, 11070, 10972, 10852, 10710, 10546, 10360, 10152, 9922, 9670, 9396, 9100, 8782, 8442, 8080, 7696, 7290, 6862, 6412, 5940, 5446, 4930, 4392, 3832, 3250, 2646, 2020, 1372, 702, 11, 0, 0},
  {16291, 94496, 232722, 77366, 41600, 39350, 31720, 24460, 21240, 22090, 21720, 19750, 15760, 16090, 16160, 15940, 15400, 14510, 13240, 11560, 9440, 9610, 9760, 9890, 10000, 10090, 10160, 10210, 10240, 10250, 10240, 10210, 10160, 10090, 10000, 9890, 9760, 9610, 9440, 9250, 9040, 8810, 8560, 8290, 8000, 7690, 7360, 7010, 6640, 6250, 5840, 5410, 4960, 4490, 4000, 3490, 2960, 2410, 1840, 1250, 640, 10, 0, 0},
  {25325, 207610, 114220, 66390, 41600, 39350, 31720, 24460, 21240, 22090, 21720, 19750, 15760, 16090, 16160, 15940, 15400, 14510, 13240, 11560, 9440, 9610, 9760, 9890, 10000, 10090, 10160, 10210, 10240, 10250, 10240, 10210, 10160, 10090, 10000, 9890, 9760, 9610, 9440, 9250, 9040, 8810, 8560, 8290, 8000, 7690, 7360, 7010, 6640, 6250, 5840, 5410, 4960, 4490, 4000, 3490, 2960, 2410, 1840, 1250, 640, 10, 0, 0},
  {30663, 301755, 102798, 59751, 37440, 35415, 28548, 22014, 19116, 19881, 19548, 17775, 14184, 14481, 14544, 14346, 13860, 13059, 11916, 10404, 8496, 8649, 8784, 8901, 9000, 9081, 9144, 9189, 9216, 9225, 9216, 9189, 9144, 9081, 9000, 8901, 8784, 8649, 8496, 8325, 8136, 7929, 7704, 7461, 7200, 6921, 6624, 6309, 5976, 5625, 5256, 4869, 4464, 4041, 3600, 3141, 2664, 2169, 1656, 1125, 576, 9, 0, 0},
  {35928, 357807, 102798, 59751, 37440, 35415, 28548, 22014, 19116, 19881, 19548, 17775, 14184, 14481, 14544, 14346, 13860, 13059, 11916, 10404, 8496, 8649, 8784, 8901, 9000, 9081, 9144, 9189, 9216, 9225, 9216, 9189, 9144, 9081, 9000, 8901, 8784, 8649, 8496, 8325, 8136, 7929, 7704, 7461, 7200, 6921, 6624, 6309, 5976, 5625, 5256, 4869, 4464, 4041, 3600, 3141, 2664, 2169, 1656, 1125, 576, 9, 0, 0},
  {39006, 377409, 102798, 59751, 37440, 35415, 28548, 22014, 19116, 19881, 19548, 17775, 14184, 14481, 14544, 14346, 13860, 13059, 11916, 10404, 8496, 8649, 8784, 8901, 9000, 9081, 9144, 9189, 9216, 9225, 9216, 9189, 9144, 9081, 9000, 8901, 8784, 8649, 8496, 8325, 8136, 7929, 7704, 7461, 7200, 6921, 6624, 6309, 5976, 5625, 5256, 4869, 4464, 4041, 3600, 3141, 2664, 2169, 1656, 1125, 576, 9, 0, 0},
  {22196, 211164, 57110, 33195, 20800, 19675, 15860, 12230, 10620, 11045, 10860, 9875, 7880, 8045, 8080, 7970, 7700, 7255, 6620, 5780, 4720, 4805, 4880, 4945, 5000, 5045, 5080, 5105, 5120, 5125, 5120, 5105, 5080, 5045, 5000, 4945, 4880, 4805, 4720, 4625, 4520, 4405, 4280, 4145, 4000, 3845, 3680, 3505, 3320, 3125, 2920, 2705, 2480, 2245, 2000, 1745, 1480, 1205, 920, 625, 320, 5, 0, 0},
};
struct DGold { u32 n, k; u64 count, digest; u32 rej; };
const DGold kD[12] = {
  {64, 32, 916312070471295267ULL, 0xa3b9e065ab0a71bdULL, 0},
  {64, 31, 860778005594247069ULL, 0x3547b42535e7a36eULL, 0},
  {64, 33, 916312070471295267ULL, 0xbe1167a7d4c69988ULL, 0},
  {64, 30, 759510004936100355ULL, 0xd6849b430b948b0dULL, 0},
  {64, 34, 860778005594247069ULL, 0xa9bf8a1ed2706717ULL, 0},
  {64, 28, 489462003181042451ULL, 0x5e7d38c8afb9e643ULL, 0},
  {64, 36, 629308289804197437ULL, 0x6f7e17dbda0c4797ULL, 0},
  {64, 24, 93993414551124795ULL, 0xdc4a9c0f64365431ULL, 0},
  {64, 40, 156655690918541325ULL, 0x41ce93315e8c3601ULL, 0},
  {63, 32, 465428353255261088ULL, 0x1c6ee1d56ad164b0ULL, 0},
  {63, 31, 450883717216034179ULL, 0x9ce2b71c6b1c36fdULL, 0},
  {62, 31, 232714176627630544ULL, 0xeaa6edcc52db8742ULL, 0},
};
u64 fnv(u64 h, const u8* p, std::size_t n) {
  for (std::size_t i = 0; i < n; ++i) h = (h ^ p[i]) * kFnvP;
  return h;
}
u64 fnv8(u64 h, u64 x) {
  u8 b[8];
  for (u32 i = 0; i < 8u; ++i) b[i] = static_cast<u8>((x >> (8u * i)) & 0xffu);
  return fnv(h, b, 8);
}
u64 xorshift(u64 x) {
  x ^= x << 13;
  x ^= x >> 7;
  x ^= x << 17;
  return x;
}
u64 seed_for(u32 n, u32 k, u32 m, u32 salt) {
  const u64 s = (static_cast<u64>(n + 1u) | (static_cast<u64>(k + 1u) << 8) | (static_cast<u64>(m) << 16) | (static_cast<u64>(salt) << 24)) * 0x9E3779B97F4A7C15ULL;
  return xorshift(xorshift(s ^ 0x2545F4914F6CDD1DULL));
}
// Naive count table for one m: T[j][s] = sum over the first part v = 1..min(m, s) of T[j-1][s-v]. No window, so no shared code with the library table.
struct Naive {
  u64 t[65][65];
  explicit Naive(u32 m) {
    for (u32 j = 0; j < 65u; ++j) {
      for (u32 s = 0; s < 65u; ++s) {
        if (j == 0u) { t[j][s] = (s == 0u) ? 1u : 0u; continue; }
        u64 sum = 0;
        for (u32 v = 1; v <= m && v <= s; ++v) sum += t[j - 1u][s - v];
        t[j][s] = sum;
      }
    }
  }
};
// The ranks of extent C for one triple: 0, count - 1, 1, count - 2, then two draws that differ from every earlier rank. rej counts the discarded draws.
void c_ranks(u32 n, u32 k, u32 m, u64 c, u64 (&r)[kNC], u32& rej) {
  r[0] = 0; r[1] = c - 1u; r[2] = 1; r[3] = c - 2u;
  u32 have = 4;
  u64 x = seed_for(n, k, m, 1);
  while (have < kNC) {
    x = xorshift(x);
    const u64 v = x % c;
    u32 dup = 0;
    for (u32 i = 0; i < have; ++i) dup += (r[i] == v) ? 1u : 0u;
    if (dup != 0u) { ++rej; continue; }
    r[have++] = v;
  }
}
// Plain oracle: the first composition by search (the smallest feasible value at each position).
void oracle_first(u32 n, u32 k, u32 m, u8* cur) {
  u32 tot = 0;
  for (u32 j = 0; j < k; ++j) {
    const u32 left = k - j - 1u;
    u32 w = 1;
    while (!(tot + w + left <= n && n <= tot + w + left * m)) ++w;
    cur[j] = static_cast<u8>(w);
    tot += w;
  }
}
// Plain oracle: the last composition (the largest feasible value at each position).
void oracle_last(u32 n, u32 k, u32 m, u8* cur) {
  u32 tot = 0;
  for (u32 j = 0; j < k; ++j) {
    const u32 left = k - j - 1u;
    u32 w = m;
    while (!(tot + w + left <= n && n <= tot + w + left * m)) --w;
    cur[j] = static_cast<u8>(w);
    tot += w;
  }
}
// Plain odometer: raise the rightmost position by 1 when the sum stays feasible (explicit bounds), then refill the rest by the same search. Returns false at the last composition.
bool oracle_next(const u8* cur, u32 n, u32 k, u32 m, u8* nxt) {
  u32 suf = 0;  // the sum of cur[i..k-1]
  for (u32 i = k; i > 0u; --i) {
    const u32 p = i - 1u;
    suf += cur[p];
    const u32 pre = n - suf;
    const u32 v = cur[p] + 1u;
    const u32 rest = k - p - 1u;
    if (v <= m && pre + v + rest <= n && n <= pre + v + rest * m) {
      for (u32 j = 0; j < p; ++j) nxt[j] = cur[j];
      nxt[p] = static_cast<u8>(v);
      u32 tot = pre + v;
      for (u32 j = p + 1u; j < k; ++j) {
        const u32 left = k - j - 1u;
        u32 w = 1;
        while (!(tot + w + left <= n && n <= tot + w + left * m)) ++w;
        nxt[j] = static_cast<u8>(w);
        tot += w;
      }
      return true;
    }
  }
  return false;
}
u32 valid_count(const u8* a, u32 n, u32 k, u32 m) {
  u32 sum = 0, bad = 0;
  for (u32 i = 0; i < k; ++i) { sum += a[i]; bad += (a[i] == 0u || a[i] > m) ? 1u : 0u; }
  return bad + ((sum == n) ? 0u : 1u);
}
// Extent A for the group g: every (n, k) for every m of the group.
void run_a(u32 g) {
  u32 bad = 0, pos = 0, zero = 0, dbad = 0;
  for (u32 m = kGroups[g][0]; m <= kGroups[g][1]; ++m) {
    const Naive nv(m);
    u64 h = kFnv0;
    u32 gp = 0, gz = 0;
    for (u32 k = 0; k <= 64u; ++k) {
      for (u32 n = 0; n <= 64u; ++n) {
        u64 c = 0;
        const BcResult r = bcomp_count(n, k, m, &c);
        bad += (r != BcResult::Ok) ? 1u : 0u;
        bad += (c != nv.t[k][n]) ? 1u : 0u;
        h = fnv8(h, c);
        if (c != 0u) ++gp; else ++gz;
      }
    }
    dbad += (h != kGold[m].a) ? 1u : 0u;
    dbad += (gp != kGold[m].pos || gz != kGold[m].zero) ? 1u : 0u;
    pos += gp; zero += gz;
  }
  CHECK(bad == 0u);
  CHECK(dbad == 0u);
  CHECK(pos + zero == (kGroups[g][1] - kGroups[g][0] + 1u) * 65u * 65u);
}
// Extent B for the group g: complete walks of every triple with 1 <= count <= kLimB.
void run_b(u32 g) {
  u32 bad = 0, dbad = 0;
  u32 hist[64] = {};
  u64 tri = 0, comps = 0, rts = 0, gtri = 0, gcomps = 0, grts = 0;
  for (u32 m = kGroups[g][0]; m <= kGroups[g][1]; ++m) {
    const Naive nv(m);
    u64 h = kFnv0;
    for (u32 k = 0; k <= 64u; ++k) {
      for (u32 n = 0; n <= 64u; ++n) {
        const u64 c = nv.t[k][n];
        if (c == 0u || c > kLimB) continue;
        ++tri;
        const u8 hd[3] = {static_cast<u8>(n), static_cast<u8>(k), static_cast<u8>(m)};
        h = fnv(h, hd, 3);
        u8 cur[64], nxt[64], lib[64], un[64];
        oracle_first(n, k, m, cur);
        u64 idx = 0;
        for (;;) {
          h = fnv(h, cur, k);
          bad += valid_count(cur, n, k, m);
          if (idx % kStepB == 0u || idx == c - 1u) {
            ++rts;
            u64 rk = 0;
            bad += (bcomp_rank(cur, k, n, m, &rk) != BcResult::Ok || rk != idx) ? 1u : 0u;
            bad += (bcomp_unrank(n, k, m, idx, un) != BcResult::Ok || std::memcmp(un, cur, k) != 0) ? 1u : 0u;
          }
          std::memcpy(lib, cur, k);
          const BcResult lr = bcomp_next(lib, k, n, m);
          const bool more = oracle_next(cur, n, k, m, nxt);
          if (more) {
            bad += (lr != BcResult::Ok || std::memcmp(lib, nxt, k) != 0) ? 1u : 0u;
            bad += (std::memcmp(cur, nxt, k) < 0) ? 0u : 1u;  // strictly increasing lexicographic order
            u32 q = 0;
            while (cur[q] == nxt[q]) ++q;
            ++hist[q];
            std::memcpy(cur, nxt, k);
            ++idx;
          } else {
            bad += (lr != BcResult::NoNext || std::memcmp(lib, cur, k) != 0) ? 1u : 0u;
            break;
          }
        }
        u8 last[64];
        oracle_last(n, k, m, last);
        bad += (std::memcmp(last, cur, k) != 0) ? 1u : 0u;
        bad += (idx + 1u != c) ? 1u : 0u;  // the walk length equals the count
        comps += c;
      }
    }
    dbad += (h != kGold[m].b) ? 1u : 0u;
    gtri += kGold[m].btri; gcomps += kGold[m].bcomp; grts += kGold[m].brt;
  }
  u32 hbad = 0;
  for (u32 p = 0; p < 64u; ++p) hbad += (hist[p] != kHist[g][p]) ? 1u : 0u;
  CHECK(bad == 0u);
  CHECK(dbad == 0u);
  CHECK(hbad == 0u);
  CHECK(tri == gtri);
  CHECK(comps == gcomps);
  CHECK(rts == grts);
}
// One sampled rank: checks and the digest feed (unrank(r), then next(unrank(r)) or a zero byte at the last).
void sample(u32 n, u32 k, u32 m, u64 c, u64 r, u64& h, u32& bad) {
  u8 a[64], nx[64], b[64];
  bad += (bcomp_unrank(n, k, m, r, a) != BcResult::Ok) ? 1u : 0u;
  bad += valid_count(a, n, k, m);
  u64 rk = 0;
  bad += (bcomp_rank(a, k, n, m, &rk) != BcResult::Ok || rk != r) ? 1u : 0u;
  h = fnv(h, a, k);
  std::memcpy(nx, a, k);
  const BcResult lr = bcomp_next(nx, k, n, m);
  if (r + 1u < c) {
    bad += (lr != BcResult::Ok || bcomp_unrank(n, k, m, r + 1u, b) != BcResult::Ok || std::memcmp(nx, b, k) != 0) ? 1u : 0u;
    h = fnv(h, nx, k);
  } else {
    bad += (lr != BcResult::NoNext || std::memcmp(nx, a, k) != 0) ? 1u : 0u;
    const u8 z = 0;
    h = fnv(h, &z, 1);
  }
}
// Extent C for the group g: six distinct sampled ranks for every triple with count above kLimB.
void run_c(u32 g) {
  u32 bad = 0, dbad = 0;
  u64 tri = 0, rej = 0, gtri = 0, grej = 0, pairs = 0;
  for (u32 m = kGroups[g][0]; m <= kGroups[g][1]; ++m) {
    const Naive nv(m);
    u64 h = kFnv0;
    for (u32 k = 0; k <= 64u; ++k) {
      for (u32 n = 0; n <= 64u; ++n) {
        const u64 c = nv.t[k][n];
        if (c <= kLimB) continue;
        ++tri;
        u64 r[kNC];
        u32 rj = 0;
        c_ranks(n, k, m, c, r, rj);
        rej += rj;
        for (u32 i = 0; i < kNC; ++i) {
          for (u32 j = i + 1u; j < kNC; ++j) bad += (r[i] == r[j]) ? 1u : 0u;
          bad += (r[i] >= c) ? 1u : 0u;
        }
        const u8 hd[3] = {static_cast<u8>(n), static_cast<u8>(k), static_cast<u8>(m)};
        h = fnv(h, hd, 3);
        for (u32 i = 0; i < kNC; ++i) { sample(n, k, m, c, r[i], h, bad); ++pairs; }
        u8 a[64], o[64];
        oracle_first(n, k, m, o);
        bad += (bcomp_unrank(n, k, m, 0, a) != BcResult::Ok || std::memcmp(a, o, k) != 0) ? 1u : 0u;
        oracle_last(n, k, m, o);
        bad += (bcomp_unrank(n, k, m, c - 1u, a) != BcResult::Ok || std::memcmp(a, o, k) != 0) ? 1u : 0u;
      }
    }
    dbad += (h != kGold[m].c) ? 1u : 0u;
    gtri += kGold[m].ctri; grej += kGold[m].crej;
  }
  CHECK(bad == 0u);
  CHECK(dbad == 0u);
  CHECK(tri == gtri);
  CHECK(rej == grej);
  CHECK(pairs == static_cast<u64>(kNC) * tri);
}
// Extent D for the triples from..to-1 of the deep list: kNDRanks draws each, none equal to a C rank of the same triple or to an earlier D rank.
void run_d(u32 from, u32 to) {
  u32 bad = 0;
  u64 pairs = 0;
  const Naive nv(64);
  for (u32 t = from; t < to; ++t) {
    const u32 n = kD[t].n, k = kD[t].k, m = 64u;
    const u64 c = nv.t[k][n];
    bad += (c != kD[t].count) ? 1u : 0u;
    bad += (c > 1000000000000000ULL) ? 0u : 1u;
    u64 cr[kNC];
    u32 rj = 0;
    c_ranks(n, k, m, c, cr, rj);
    std::set<u64> used(cr, cr + kNC);
    u64 x = seed_for(n, k, m, 2);
    u64 h = fnv(kFnv0, std::vector<u8>{static_cast<u8>(n), static_cast<u8>(k), static_cast<u8>(m)}.data(), 3);
    u32 got = 0, drej = 0;
    while (got < kNDRanks) {
      x = xorshift(x);
      const u64 r = x % c;
      if (!used.insert(r).second) { ++drej; continue; }
      sample(n, k, m, c, r, h, bad);
      ++got;
      ++pairs;
    }
    bad += (h != kD[t].digest) ? 1u : 0u;
    bad += (drej != kD[t].rej) ? 1u : 0u;
    bad += (used.size() != kNC + kNDRanks) ? 1u : 0u;
  }
  CHECK(bad == 0u);
  CHECK(pairs == static_cast<u64>(kNDRanks) * (to - from));
}
const u32 kBadVals[] = {65u, 66u, 100u, 4294967295u};
}  // namespace
namespace {
using Vec = std::vector<u8>;
Vec V(std::initializer_list<int> l) {
  Vec v;
  for (const int x : l) v.push_back(static_cast<u8>(x));
  return v;
}
u32 count_fail = 0;
void expect_count(u32 n, u32 k, u32 m, u64 c) {
  u64 out = 0xDEADBEEFULL;
  if (bcomp_count(n, k, m, &out) != BcResult::Ok || out != c) ++count_fail;
}
void expect_rank(const Vec& p, u32 n, u32 m, u64 r) {
  u64 out = 0xDEADBEEFULL;
  const u32 k = static_cast<u32>(p.size());
  u8 dummy = 0;
  if (bcomp_rank(k == 0u ? &dummy : p.data(), k, n, m, &out) != BcResult::Ok || out != r) ++count_fail;
}
void expect_unrank(u32 n, u32 k, u32 m, u64 r, const Vec& want) {
  u8 buf[70];
  std::memset(buf, 0xA5, sizeof(buf));
  if (bcomp_unrank(n, k, m, r, buf) != BcResult::Ok) { ++count_fail; return; }
  if (want.size() != k || (k != 0u && std::memcmp(buf, want.data(), k) != 0)) ++count_fail;
  for (u32 i = k; i < 70u; ++i) count_fail += (buf[i] == 0xA5u) ? 0u : 1u;  // nothing written beyond k bytes
}
void expect_next(Vec p, u32 n, u32 m, bool ok, const Vec& want) {
  const u32 k = static_cast<u32>(p.size());
  u8 dummy = 0;
  const Vec before = p;
  const BcResult r = bcomp_next(k == 0u ? &dummy : p.data(), k, n, m);
  if (ok) {
    if (r != BcResult::Ok || p != want) ++count_fail;
  } else if (r != BcResult::NoNext || p != before) {
    ++count_fail;
  }
}
Vec ones_then(u32 ones, u32 last) {
  Vec v(ones, 1);
  v.push_back(static_cast<u8>(last));
  return v;
}
}  // namespace

TEST_CASE("bcomp header examples", "[bcomp]") {
  count_fail = 0;
  const u32 ce[][4] = {{0, 0, 1, 1}, {5, 0, 3, 0}, {4, 2, 3, 3}, {6, 3, 3, 7}, {5, 3, 2, 3}, {7, 2, 3, 0}, {8, 8, 1, 1}, {9, 3, 9, 28}, {10, 4, 4, 44}, {12, 5, 3, 30},
                       {20, 6, 5, 1506}, {40, 20, 3, 377379369}, {64, 1, 64, 1}, {64, 1, 63, 0}, {64, 2, 63, 63}, {64, 10, 10, 271421810}, {64, 32, 2, 1}, {64, 64, 64, 1}};
  for (const auto& e : ce) expect_count(e[0], e[1], e[2], e[3]);
  expect_count(64, 16, 64, 122131734269895ULL);
  expect_count(64, 32, 64, 916312070471295267ULL);
  expect_rank(V({1, 3}), 4, 3, 0); expect_rank(V({2, 2}), 4, 3, 1); expect_rank(V({3, 1}), 4, 3, 2);
  expect_rank(V({2, 2, 2}), 6, 3, 3); expect_rank(V({3, 2, 1}), 6, 3, 6);
  expect_rank(V({1, 1, 4, 4}), 10, 4, 0); expect_rank(V({2, 1, 3, 4}), 10, 4, 10); expect_rank(V({2, 2, 3, 3}), 10, 4, 13); expect_rank(V({4, 4, 1, 1}), 10, 4, 43);
  expect_rank(V({3, 3, 3, 3, 4, 4}), 20, 5, 547); expect_rank(V({5, 5, 5, 3, 1, 1}), 20, 5, 1505);
  expect_rank(V({2, 3, 3, 2, 2}), 12, 3, 12); expect_rank(V({3, 3, 3, 2, 1}), 12, 3, 29);
  expect_rank(V({3, 3, 3}), 9, 9, 15); expect_rank(V({2, 3, 4}), 9, 9, 9); expect_rank(V({}), 0, 1, 0);
  expect_unrank(6, 3, 3, 4, V({2, 3, 1}));
  expect_unrank(10, 4, 4, 22, V({3, 1, 2, 4}));
  expect_unrank(20, 6, 5, 100, V({1, 4, 5, 1, 5, 4}));
  expect_unrank(12, 5, 3, 10, V({2, 3, 2, 3, 2}));
  expect_unrank(64, 32, 64, 0, ones_then(31, 33));
  {
    Vec w = V({33});
    w.insert(w.end(), 31, 1);
    expect_unrank(64, 32, 64, 916312070471295266ULL, w);
  }
  expect_unrank(64, 2, 63, 0, V({1, 63})); expect_unrank(64, 2, 63, 62, V({63, 1}));
  expect_unrank(64, 1, 64, 0, V({64}));
  expect_unrank(64, 64, 64, 0, Vec(64, 1));
  expect_unrank(64, 10, 10, 200000000, V({9, 3, 6, 5, 8, 9, 3, 4, 8, 9}));
  expect_unrank(40, 20, 3, 100000000, V({1, 3, 2, 2, 1, 1, 3, 3, 3, 1, 2, 2, 3, 2, 3, 2, 3, 1, 1, 1}));
  expect_unrank(0, 0, 1, 0, V({}));
  {
    u8 buf[4] = {7, 7, 7, 7};
    count_fail += (bcomp_unrank(4, 2, 3, 3, buf) == BcResult::RankTooLarge) ? 0u : 1u;
    count_fail += (bcomp_unrank(5, 0, 3, 0, buf) == BcResult::RankTooLarge) ? 0u : 1u;
    count_fail += (bcomp_unrank(7, 2, 3, 0, buf) == BcResult::RankTooLarge) ? 0u : 1u;
    count_fail += (buf[0] == 7u && buf[1] == 7u && buf[2] == 7u && buf[3] == 7u) ? 0u : 1u;
  }
  {
    u8 a1[2] = {1, 4}, a2[2] = {0, 4}, a3[3] = {1, 1, 3}, d = 0;
    u64 out = 99;
    count_fail += (bcomp_rank(a1, 2, 5, 3, &out) == BcResult::BadParts) ? 0u : 1u;
    count_fail += (bcomp_rank(a2, 2, 4, 4, &out) == BcResult::BadParts) ? 0u : 1u;
    count_fail += (bcomp_rank(a3, 3, 6, 3, &out) == BcResult::BadParts) ? 0u : 1u;
    count_fail += (bcomp_rank(&d, 0, 1, 3, &out) == BcResult::BadParts) ? 0u : 1u;
    count_fail += (out == 99u) ? 0u : 1u;
  }
  expect_next(V({1, 3}), 4, 3, true, V({2, 2})); expect_next(V({2, 2}), 4, 3, true, V({3, 1})); expect_next(V({3, 1}), 4, 3, false, V({}));
  expect_next(V({1, 1, 4, 4}), 10, 4, true, V({1, 2, 3, 4})); expect_next(V({1, 2, 3, 4}), 10, 4, true, V({1, 2, 4, 3})); expect_next(V({4, 4, 1, 1}), 10, 4, false, V({}));
  expect_next(V({2, 2, 2}), 6, 3, true, V({2, 3, 1})); expect_next(V({3, 2, 1}), 6, 3, false, V({}));
  expect_next(V({64}), 64, 64, false, V({})); expect_next(V({}), 0, 1, false, V({}));
  CHECK(count_fail == 0u);
}

TEST_CASE("bcomp errors, check order and nothing written on failure", "[bcomp]") {
  u32 bad = 0;
  u8 buf[70];
  u8 parts0[70] = {};
  u64 out = 0;
  // A null pointer wins over everything, even with k = 0 and bad arguments.
  bad += (bcomp_count(4, 2, 3, nullptr) == BcResult::NullArgument) ? 0u : 1u;
  bad += (bcomp_count(65, 65, 0, nullptr) == BcResult::NullArgument) ? 0u : 1u;
  bad += (bcomp_rank(nullptr, 0, 0, 1, &out) == BcResult::NullArgument) ? 0u : 1u;
  bad += (bcomp_rank(parts0, 0, 0, 1, nullptr) == BcResult::NullArgument) ? 0u : 1u;
  bad += (bcomp_rank(nullptr, 65, 65, 65, nullptr) == BcResult::NullArgument) ? 0u : 1u;
  bad += (bcomp_unrank(0, 0, 1, 0, nullptr) == BcResult::NullArgument) ? 0u : 1u;
  bad += (bcomp_unrank(65, 0, 0, 0, nullptr) == BcResult::NullArgument) ? 0u : 1u;
  bad += (bcomp_next(nullptr, 0, 0, 1) == BcResult::NullArgument) ? 0u : 1u;
  bad += (bcomp_next(nullptr, 65, 0, 0) == BcResult::NullArgument) ? 0u : 1u;
  const Naive n1(1), n2(2), n64(64);
  const u32 ns[] = {0, 1, 2, 63, 64, 65, 4294967295u};
  const u32 ks[] = {0, 1, 2, 63, 64, 65, 4294967295u};
  const u32 ms[] = {0, 1, 2, 64, 65, 4294967295u};
  u32 combos = 0;
  for (const u32 n : ns) {
    for (const u32 k : ks) {
      for (const u32 m : ms) {
        ++combos;
        const bool badarg = n > 64u || k > 64u || m == 0u || m > 64u;
        u64 c = 0xDEADBEEFULL;
        const BcResult rc = bcomp_count(n, k, m, &c);
        u64 want = 0;
        if (!badarg) want = (m == 1u ? n1.t[k][n] : (m == 2u ? n2.t[k][n] : n64.t[k][n]));
        bad += (badarg ? (rc == BcResult::BadArgument && c == 0xDEADBEEFULL) : (rc == BcResult::Ok && c == want)) ? 0u : 1u;
        std::memset(buf, 0xA5, sizeof(buf));
        const BcResult ru = bcomp_unrank(n, k, m, 0, buf);
        const BcResult wantu = badarg ? BcResult::BadArgument : (want > 0u ? BcResult::Ok : BcResult::RankTooLarge);
        bad += (ru == wantu) ? 0u : 1u;
        if (ru != BcResult::Ok) { for (u32 i = 0; i < 70u; ++i) bad += (buf[i] == 0xA5u) ? 0u : 1u; }
        u8 zero[70] = {};
        const bool zvalid = !badarg && valid_count(zero, n, k, m) == 0u;  // zeros: valid only for k = 0 and n = 0
        out = 0xDEADBEEFULL;
        const BcResult rr = bcomp_rank(zero, k, n, m, &out);
        bad += (badarg ? (rr == BcResult::BadArgument && out == 0xDEADBEEFULL) : (zvalid ? (rr == BcResult::Ok && out == 0u) : (rr == BcResult::BadParts && out == 0xDEADBEEFULL))) ? 0u : 1u;
        u8 z2[70] = {};
        const BcResult rn = bcomp_next(z2, k, n, m);
        bad += (badarg ? (rn == BcResult::BadArgument) : (zvalid ? (rn == BcResult::NoNext) : (rn == BcResult::BadParts))) ? 0u : 1u;
        for (u32 i = 0; i < 70u; ++i) bad += (z2[i] == 0u) ? 0u : 1u;
      }
    }
  }
  CHECK(combos == 7u * 7u * 6u);
  // BadParts: a part 0, a part above m, the sum one too small or too large, with the arrays left unchanged; BadArgument comes first.
  {
    u8 a[3] = {2, 2, 2};
    out = 5;
    bad += (bcomp_rank(a, 3, 7, 3, &out) == BcResult::BadParts && out == 5u) ? 0u : 1u;
    bad += (bcomp_rank(a, 3, 5, 3, &out) == BcResult::BadParts) ? 0u : 1u;
    bad += (bcomp_next(a, 3, 7, 3) == BcResult::BadParts && a[0] == 2u && a[1] == 2u && a[2] == 2u) ? 0u : 1u;
    bad += (bcomp_next(a, 3, 6, 1) == BcResult::BadParts) ? 0u : 1u;
    u8 big[2] = {65, 0};
    bad += (bcomp_rank(big, 2, 64, 64, &out) == BcResult::BadParts) ? 0u : 1u;
    u8 sum65[2] = {64, 1};
    bad += (bcomp_next(sum65, 2, 64, 64) == BcResult::BadParts) ? 0u : 1u;
    bad += (bcomp_rank(sum65, 2, 65, 64, &out) == BcResult::BadArgument) ? 0u : 1u;
    u8 k64[64];
    std::memset(k64, 1, 64);
    bad += (bcomp_next(k64, 64, 63, 64) == BcResult::BadParts) ? 0u : 1u;
    bad += (bcomp_next(k64, 64, 64, 64) == BcResult::NoNext) ? 0u : 1u;
  }
  // RankTooLarge at count, count + 1 and the largest u64; count - 1 is fine. Count 0: every rank.
  const u32 tr[][3] = {{4, 2, 3}, {10, 4, 4}, {64, 32, 64}, {64, 64, 64}, {5, 0, 3}, {7, 2, 3}, {64, 1, 63}, {0, 0, 1}, {64, 1, 64}};
  for (const auto& t : tr) {
    u64 c = 0;
    bad += (bcomp_count(t[0], t[1], t[2], &c) == BcResult::Ok) ? 0u : 1u;
    const u64 rs[] = {c, c + 1u, 0xFFFFFFFFFFFFFFFFULL};
    for (const u64 r : rs) {
      if (r < c) continue;
      std::memset(buf, 0xA5, sizeof(buf));
      bad += (bcomp_unrank(t[0], t[1], t[2], r, buf) == BcResult::RankTooLarge) ? 0u : 1u;
      for (u32 i = 0; i < 70u; ++i) bad += (buf[i] == 0xA5u) ? 0u : 1u;
    }
    if (c > 0u) bad += (bcomp_unrank(t[0], t[1], t[2], c - 1u, buf) == BcResult::Ok) ? 0u : 1u;
    if (c == 0u) bad += (bcomp_unrank(t[0], t[1], t[2], 0, buf) == BcResult::RankTooLarge) ? 0u : 1u;
  }
  CHECK(bad == 0u);
}

TEST_CASE("bcomp boundary k = 0", "[bcomp]") {
  count_fail = 0;
  u8 d = 0;
  for (u32 m = 1; m <= 64u; ++m) {
    expect_count(0, 0, m, 1);
    expect_rank(V({}), 0, m, 0);
    expect_unrank(0, 0, m, 0, V({}));
    for (u32 n = 1; n <= 64u; ++n) {
      expect_count(n, 0, m, 0);
      u64 out = 0;
      count_fail += (bcomp_rank(&d, 0, n, m, &out) == BcResult::BadParts) ? 0u : 1u;
      count_fail += (bcomp_unrank(n, 0, m, 0, &d) == BcResult::RankTooLarge) ? 0u : 1u;
      count_fail += (bcomp_next(&d, 0, n, m) == BcResult::BadParts) ? 0u : 1u;
    }
    count_fail += (bcomp_next(&d, 0, 0, m) == BcResult::NoNext) ? 0u : 1u;
    count_fail += (bcomp_unrank(0, 0, m, 1, &d) == BcResult::RankTooLarge) ? 0u : 1u;
  }
  CHECK(count_fail == 0u);
}

TEST_CASE("bcomp boundary m = 1 rows", "[bcomp]") {
  count_fail = 0;
  for (u32 k = 0; k <= 64u; ++k) {
    for (u32 n = 0; n <= 64u; ++n) {
      expect_count(n, k, 1, (n == k) ? 1u : 0u);
      if (n == k && k > 0u) {
        expect_unrank(n, k, 1, 0, Vec(k, 1));
        expect_rank(Vec(k, 1), n, 1, 0);
        expect_next(Vec(k, 1), n, 1, false, V({}));
        u8 b[64];
        count_fail += (bcomp_unrank(n, k, 1, 1, b) == BcResult::RankTooLarge) ? 0u : 1u;
      }
    }
  }
  CHECK(count_fail == 0u);
}

TEST_CASE("bcomp boundary m = 64 rows", "[bcomp]") {
  count_fail = 0;
  u64 pas[65][65] = {};
  for (u32 a = 0; a <= 64u; ++a) {
    pas[a][0] = 1;
    for (u32 b = 1; b <= a; ++b) pas[a][b] = pas[a - 1u][b - 1u] + ((b <= a - 1u) ? pas[a - 1u][b] : 0u);
  }
  for (u32 k = 0; k <= 64u; ++k) {
    for (u32 n = 0; n <= 64u; ++n) {
      u64 want = 0;
      if (k == 0u) want = (n == 0u) ? 1u : 0u;
      else if (n >= k) want = pas[n - 1u][k - 1u];  // no part can exceed n <= 64: the unrestricted compositions
      expect_count(n, k, 64, want);
    }
  }
  CHECK(count_fail == 0u);
  CHECK(pas[63][31] == 916312070471295267ULL);
}

TEST_CASE("bcomp boundary k = 1 and k = n", "[bcomp]") {
  count_fail = 0;
  for (u32 m = 1; m <= 64u; ++m) {
    for (u32 n = 0; n <= 64u; ++n) {
      expect_count(n, 1, m, (n >= 1u && n <= m) ? 1u : 0u);
      if (n >= 1u) {
        expect_count(n, n, m, 1);
        expect_unrank(n, n, m, 0, Vec(n, 1));
        expect_next(Vec(n, 1), n, m, false, V({}));
      }
      if (n >= 1u && n <= m) {
        expect_unrank(n, 1, m, 0, V({static_cast<int>(n)}));
        expect_rank(V({static_cast<int>(n)}), n, m, 0);
        expect_next(V({static_cast<int>(n)}), n, m, false, V({}));
      }
    }
  }
  CHECK(count_fail == 0u);
}

TEST_CASE("bcomp limits n = k = m = 64 and the largest counts", "[bcomp]") {
  count_fail = 0;
  expect_count(64, 64, 64, 1);
  expect_count(64, 32, 64, 916312070471295267ULL);
  expect_count(64, 31, 64, 860778005594247069ULL);
  expect_count(64, 33, 64, 916312070471295267ULL);
  expect_count(64, 63, 64, 63);
  expect_count(64, 64, 1, 1);
  expect_count(64, 1, 63, 0);
  expect_count(63, 32, 64, 465428353255261088ULL);
  CHECK(count_fail == 0u);
  count_fail = 0;
  // first and last rank, and rank 2^64 - 1 is too large, at the largest count
  const u64 last = 916312070471295266ULL;
  Vec lastv = V({33});
  lastv.insert(lastv.end(), 31, 1);
  expect_unrank(64, 32, 64, 0, ones_then(31, 33));
  expect_unrank(64, 32, 64, last, lastv);
  expect_rank(ones_then(31, 33), 64, 64, 0);
  expect_rank(lastv, 64, 64, last);
  expect_next(lastv, 64, 64, false, V({}));
  expect_next(Vec(64, 1), 64, 64, false, V({}));
  expect_unrank(64, 64, 64, 0, Vec(64, 1));
  expect_rank(Vec(64, 1), 64, 64, 0);
  u8 b[64];
  count_fail += (bcomp_unrank(64, 32, 64, last + 1u, b) == BcResult::RankTooLarge) ? 0u : 1u;
  count_fail += (bcomp_unrank(64, 32, 64, 0xFFFFFFFFFFFFFFFFULL, b) == BcResult::RankTooLarge) ? 0u : 1u;
  // one before the last: the next one is the last
  u8 pv[64];
  count_fail += (bcomp_unrank(64, 32, 64, last - 1u, pv) == BcResult::Ok) ? 0u : 1u;
  count_fail += (bcomp_next(pv, 32, 64, 64) == BcResult::Ok && std::memcmp(pv, lastv.data(), 32) == 0) ? 0u : 1u;
  CHECK(count_fail == 0u);
}

TEST_CASE("bcomp next at every carry position", "[bcomp]") {
  // For each position p from 0 to k - 2 build the composition whose rightmost raisable position is p (p ones before, a 1 at p, then the largest suffix) and check the step.
  // Position k - 1 can never be the first changed position (the last part cannot change alone).
  u32 bad = 0;
  u32 tested = 0, p32 = 0;
  const u32 tr[][3] = {{64, 32, 64}, {64, 40, 64}, {64, 20, 64}, {64, 50, 64}, {64, 63, 64}, {64, 32, 3}, {64, 40, 3}, {64, 33, 2}, {40, 20, 3}, {64, 16, 64}, {64, 10, 10}, {20, 6, 5}, {64, 64, 64}};
  for (const auto& t : tr) {
    const u32 n = t[0], k = t[1], m = t[2];
    for (u32 p = 0; p + 1u < k; ++p) {
      const u32 q = k - p - 1u;
      const u32 s = n - p - 1u;
      if (m < 2u || s <= q || s > q * m) continue;  // s > q: the raised part must leave a feasible suffix
      u8 cur[64], want[64], lib[64];
      for (u32 i = 0; i < p; ++i) cur[i] = 1;
      cur[p] = 1;
      oracle_last(s, q, m, cur + p + 1u);
      bad += valid_count(cur, n, k, m);
      std::memcpy(lib, cur, k);
      const bool more = oracle_next(cur, n, k, m, want);
      bad += (more && bcomp_next(lib, k, n, m) == BcResult::Ok && std::memcmp(lib, want, k) == 0) ? 0u : 1u;
      u32 d = 0;
      while (d < k && cur[d] == lib[d]) ++d;
      bad += (d == p) ? 0u : 1u;
      ++tested;
      if (n == 64u && k == 32u && m == 64u) ++p32;
    }
  }
  CHECK(bad == 0u);
  CHECK(p32 == 31u);
  CHECK(tested == 277u);
}
TEST_CASE("bcomp count exhaustive m 1 to 12", "[bcomp]") { run_a(0); }
TEST_CASE("bcomp count exhaustive m 13 to 22", "[bcomp]") { run_a(1); }
TEST_CASE("bcomp count exhaustive m 23 to 32", "[bcomp]") { run_a(2); }
TEST_CASE("bcomp count exhaustive m 33 to 41", "[bcomp]") { run_a(3); }
TEST_CASE("bcomp count exhaustive m 42 to 50", "[bcomp]") { run_a(4); }
TEST_CASE("bcomp count exhaustive m 51 to 59", "[bcomp]") { run_a(5); }
TEST_CASE("bcomp count exhaustive m 60 to 64", "[bcomp]") { run_a(6); }
TEST_CASE("bcomp walks exhaustive m 1 to 12", "[bcomp]") { run_b(0); }
TEST_CASE("bcomp walks exhaustive m 13 to 22", "[bcomp]") { run_b(1); }
TEST_CASE("bcomp walks exhaustive m 23 to 32", "[bcomp]") { run_b(2); }
TEST_CASE("bcomp walks exhaustive m 33 to 41", "[bcomp]") { run_b(3); }
TEST_CASE("bcomp walks exhaustive m 42 to 50", "[bcomp]") { run_b(4); }
TEST_CASE("bcomp walks exhaustive m 51 to 59", "[bcomp]") { run_b(5); }
TEST_CASE("bcomp walks exhaustive m 60 to 64", "[bcomp]") { run_b(6); }
TEST_CASE("bcomp sampled ranks m 1 to 12", "[bcomp]") { run_c(0); }
TEST_CASE("bcomp sampled ranks m 13 to 22", "[bcomp]") { run_c(1); }
TEST_CASE("bcomp sampled ranks m 23 to 32", "[bcomp]") { run_c(2); }
TEST_CASE("bcomp sampled ranks m 33 to 41", "[bcomp]") { run_c(3); }
TEST_CASE("bcomp sampled ranks m 42 to 50", "[bcomp]") { run_c(4); }
TEST_CASE("bcomp sampled ranks m 51 to 59", "[bcomp]") { run_c(5); }
TEST_CASE("bcomp sampled ranks m 60 to 64", "[bcomp]") { run_c(6); }
TEST_CASE("bcomp deep ranks triples 1 to 6", "[bcomp]") { run_d(0, 6); }
TEST_CASE("bcomp deep ranks triples 7 to 12", "[bcomp]") { run_d(6, 12); }
TEST_CASE("bcomp extent bookkeeping", "[bcomp]") {
  u64 pos = 0, zero = 0, btri = 0, bcomp = 0, brt = 0, ctri = 0, crej = 0;
  for (u32 m = 1; m <= 64u; ++m) {
    pos += kGold[m].pos; zero += kGold[m].zero; btri += kGold[m].btri; bcomp += kGold[m].bcomp; brt += kGold[m].brt; ctri += kGold[m].ctri; crej += kGold[m].crej;
  }
  CHECK(pos == 125360ULL);
  CHECK(zero == 145040ULL);
  CHECK(pos + zero == 270400ULL);
  CHECK(btri == 24593ULL);
  CHECK(bcomp == 7306043ULL);
  CHECK(brt == 261533ULL);
  CHECK(ctri == 100767ULL);
  CHECK(crej == 16ULL);
  CHECK(ctri * kNC == 604602ULL);
  CHECK(12ULL * kNDRanks == 240000ULL);
  CHECK(brt + ctri * kNC + 12ULL * kNDRanks == 1106135ULL);
  u32 cover = 0;
  for (u32 g = 0; g < 7u; ++g) {
    cover += kGroups[g][1] - kGroups[g][0] + 1u;
    CHECK(kGroups[g][0] == (g == 0u ? 1u : kGroups[g - 1u][1] + 1u));
  }
  CHECK(cover == 64u);
  CHECK(kGroups[6][1] == 64u);
  u64 steps = 0, last_pos = 0;
  for (u32 g = 0; g < 7u; ++g) {
    for (u32 p = 0; p < 64u; ++p) steps += kHist[g][p];
    last_pos += kHist[g][63];
  }
  CHECK(steps + btri == bcomp);  // every composition of a walk except the last has a step
  CHECK(last_pos == 0u);
}

