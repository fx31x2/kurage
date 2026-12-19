#include "world.h"

#include <algorithm>

namespace {

constexpr double kStep = 1.0 / 60;
// スリープ明けなどで間が空いても、一気に進めない。
constexpr double kMaxElapsed = 0.1;

}  // namespace

World::World(Vec2 bounds, int count) : bounds_(bounds) {
    setCount(count);
}

void World::resize(Vec2 bounds) {
    if (bounds.x == bounds_.x && bounds.y == bounds_.y) return;
    if (bounds_.x > 0 && bounds_.y > 0 && bounds.x > 0 && bounds.y > 0) {
        for (Jellyfish& jellyfish : jellyfish_) jellyfish.rescale(bounds_, bounds);
    }
    bounds_ = bounds;
}

void World::setCount(int count) {
    while (static_cast<int>(jellyfish_.size()) > count) jellyfish_.pop_back();
    while (static_cast<int>(jellyfish_.size()) < count) addJellyfish();
}

void World::addJellyfish() {
    const auto random = [this](float from, float to) {
        return std::uniform_real_distribution<float>(from, to)(random_);
    };
    const Vec2 start{bounds_.x * random(0.15f, 0.85f), bounds_.y * random(0.3f, 0.75f)};
    // 1匹目は決まった大きさにし、仲間には大小をつける。
    const float size = jellyfish_.empty() ? 1.1f : random(0.65f, 1.25f);
    jellyfish_.emplace_back(start, size, random_);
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
