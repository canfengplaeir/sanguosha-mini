#pragma once
// ==================== 确定性随机数（跨平台/可回放/可序列化） ====================
// 不使用 std::mt19937 + std::uniform_int_distribution / std::shuffle：
// 标准库对分布算法与洗牌实现未做逐位规定，不同标准库（libstdc++/libc++/MSVC STL）结果可能不同。
// 这里采用固定算法 xoshiro256** + 拒绝采样 + Fisher-Yates，保证同 seed 在任意平台产生同一序列。
#include <cstdint>
#include <chrono>
#include <vector>
#include <utility>

struct Rng {
    std::uint64_t s[4];

    Rng() { seed(0x9E3779B97F4A7C15ULL); }
    explicit Rng(std::uint64_t seedValue) { seed(seedValue); }

    static std::uint64_t splitmix64(std::uint64_t& x) {
        std::uint64_t z = (x += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }

    void seed(std::uint64_t seedValue) {
        std::uint64_t x = seedValue;
        s[0] = splitmix64(x);
        s[1] = splitmix64(x);
        s[2] = splitmix64(x);
        s[3] = splitmix64(x);
    }

    static std::uint64_t rotl(std::uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }

    std::uint64_t nextU64() {
        const std::uint64_t result = rotl(s[1] * 5, 7) * 9;
        const std::uint64_t t = s[1] << 17;
        s[2] ^= s[0];
        s[3] ^= s[1];
        s[1] ^= s[2];
        s[0] ^= s[3];
        s[2] ^= t;
        s[3] = rotl(s[3], 45);
        return result;
    }

    // [0, n) 内均匀随机整数（拒绝采样消除模偏差）；n <= 0 返回 0
    int below(int n) {
        if (n <= 1) return 0;
        const std::uint64_t range = (std::uint64_t)n;
        const std::uint64_t threshold = (0ULL - range) % range; // 2^64 mod range
        for (;;) {
            std::uint64_t r = nextU64();
            if (r >= threshold) return (int)(r % range);
        }
    }

    // 原地 Fisher-Yates 洗牌
    template <typename T>
    void shuffle(std::vector<T>& v) {
        for (int i = (int)v.size() - 1; i > 0; --i) {
            int j = below(i + 1);
            if (j != i) std::swap(v[(size_t)i], v[(size_t)j]);
        }
    }
};

// 由主种子与流编号派生独立子种子（不消耗任何游戏 RNG 状态）
inline std::uint64_t deriveSeed(std::uint64_t master, std::uint64_t stream) {
    std::uint64_t x = master ^ (stream * 0xD1B54A32D192ED03ULL + 0x94D049BB133111EBULL);
    return Rng::splitmix64(x);
}

// 默认非确定性种子（仅交互式开局使用；回放/自检请用显式 seed）
inline std::uint64_t timeBasedSeed() {
    std::uint64_t t = (std::uint64_t)std::chrono::high_resolution_clock::now().time_since_epoch().count();
    return Rng::splitmix64(t);
}
