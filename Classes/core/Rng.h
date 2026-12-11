#pragma once

#include <cstdint>
#include <random>

namespace sbire {

// 可复现随机数：联机时房主把种子放进 START 消息，双方洗牌顺序一致。
class Rng {
public:
    explicit Rng(std::uint32_t seed = std::random_device{}()) : engine_(seed), seed_(seed) {}

    std::mt19937& engine() {
        return engine_;
    }
    std::uint32_t seed() const {
        return seed_;
    }

    int nextInt(int minInclusive, int maxInclusive) {
        std::uniform_int_distribution<int> dist(minInclusive, maxInclusive);
        return dist(engine_);
    }

private:
    std::mt19937 engine_;
    std::uint32_t seed_ = 0;
};

}  // namespace sbire
