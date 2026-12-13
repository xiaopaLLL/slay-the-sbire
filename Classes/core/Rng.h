#pragma once

#include <cstdint>
#include <random>

namespace sbire {

// 地图生成、整局流程和单场战斗各自持有随机数引擎。复现时还需保持调用顺序和标准库一致。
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
