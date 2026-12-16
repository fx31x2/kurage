#pragma once

#include <random>
#include <vector>

#include "jellyfish.h"
#include "vec2.h"

class LineRenderer;

// クラゲたちが泳ぐ場所。
class World {
public:
    World(Vec2 bounds, int count);

    void resize(Vec2 bounds) { bounds_ = bounds; }
    void setCount(int count);
    // 前回から経った秒数だけ進める。
    void advance(double elapsed);
    void draw(LineRenderer& lines) const;

    const std::vector<Jellyfish>& jellyfish() const { return jellyfish_; }

private:
    void addJellyfish();

    Vec2 bounds_;
    double time_ = 0;
    double pending_ = 0;
    std::mt19937 random_{std::random_device{}()};
    std::vector<Jellyfish> jellyfish_;
};
