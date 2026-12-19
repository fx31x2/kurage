#pragma once

#include <random>
#include <vector>

#include "vec2.h"

class LineRenderer;

// 傘の拍動で進み、触手と口腕を引きずって泳ぐクラゲ。
class Jellyfish {
public:
    Jellyfish(Vec2 position, float size, std::mt19937& random);

    // time は泳ぎ始めてからの秒数、bounds は泳げる範囲の大きさ。
    void update(double time, float dt, Vec2 bounds, std::mt19937& random);
    void draw(LineRenderer& lines, double time) const;

    Vec2 position() const { return position_; }
    // 泳げる範囲の大きさが変わったとき、範囲の中で同じ割合の場所へ移す。
    void rescale(Vec2 from, Vec2 to);
    // 傘の輪郭。position からの相対位置で返す。
    std::vector<Vec2> bellOutline() const;

private:
    // 根元が傘につながった、触手や口腕1本分の節の連なり。
    struct Strand {
        float anchor;  // 傘のどこから生えるか。左端が -1、右端が 1。
        float phase;
        float strength;
        std::vector<Vec2> nodes;
    };

    // 触手と口腕の揺れ方の違い。
    struct Sway {
        float anchorWidth;
        float anchorY;
        float segmentLength;
        float amplitude;
        float drag;
    };

    Strand makeStrand(float anchor, int count, float strength, std::mt19937& random) const;
    void chooseDestination(Vec2 bounds, std::mt19937& random);
    void steer(float dt, Vec2 bounds, std::mt19937& random);
    void swim(float dt);
    void trail(std::vector<Strand>& strands, const Sway& sway, double time);

    void drawTentacles(LineRenderer& lines) const;
    void drawArms(LineRenderer& lines, double time) const;
    void drawBell(LineRenderer& lines, double time) const;

    float contraction() const;
    float bellWidth() const;
    float bellHeight() const;
    Vec2 toWorld(float x, float y) const;

    Vec2 position_;
    Vec2 velocity_;
    float size_;
    float angle_;
    Vec2 destination_;
    float journeyTime_ = 0;  // 次の行き先を選ぶまでの秒数
    float detour_ = 0;       // 行き先からそらす角度
    float turnRate_ = 0.6f;
    float pace_ = 1;  // 拍動の速さ
    bool resting_ = false;
    float pulse_;
    std::vector<Strand> tentacles_;
    std::vector<Strand> arms_;
};
