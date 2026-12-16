#include "world.h"

#include <algorithm>

namespace {

constexpr double kStep = 1.0 / 60;
// スリープ明けなどで間が空いても、一気に進めない。
constexpr double kMaxElapsed = 0.1;

}  // namespace

World::World(Vec2 bounds) : bounds_(bounds) {
    std::uniform_real_distribution<float> random(0, 1);
    const Vec2 start{bounds_.x * (0.3f + random(random_) * 0.4f),
                     bounds_.y * (0.4f + random(random_) * 0.3f)};
    jellyfish_.emplace_back(start, 1.1f, random_);
}

// 触手の揺れは1回の更新ごとに決まるので、間隔を一定にして進める。
void World::advance(double elapsed) {
    pending_ += std::clamp(elapsed, 0.0, kMaxElapsed);
    while (pending_ >= kStep) {
        pending_ -= kStep;
        time_ += kStep;
        for (Jellyfish& jellyfish : jellyfish_) {
            jellyfish.update(time_, static_cast<float>(kStep), bounds_, random_);
        }
    }
}

void World::draw(LineRenderer& lines) const {
    for (const Jellyfish& jellyfish : jellyfish_) jellyfish.draw(lines, time_);
}
