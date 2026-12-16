#include "jellyfish.h"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "line_renderer.h"

namespace {

constexpr float kPi = std::numbers::pi_v<float>;
constexpr float kTau = kPi * 2;

constexpr int kTentacleCount = 14;
constexpr int kArmCount = 4;
constexpr int kArmNodes = 14;
constexpr float kBellWidth = 44;
constexpr float kBellHeight = 38;

float random01(std::mt19937& random) {
    return std::uniform_real_distribution<float>(0, 1)(random);
}

float smoothstep(float from, float to, float x) {
    const float t = std::clamp((x - from) / (to - from), 0.0f, 1.0f);
    return t * t * (3 - 2 * t);
}

// 長く動かしても粗くならないよう、時間との計算は double で行う。
float wave(double time, double speed, float offset) {
    return static_cast<float>(std::sin(time * speed + offset));
}

void addLine(LineRenderer& lines, Vec2 a, Vec2 b, float alpha, float width) {
    if (alpha > 0.002f) lines.add(a, b, alpha, width);
}

// a から b への向き。
Vec2 direction(Vec2 a, Vec2 b) {
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float length = std::max(std::hypot(dx, dy), 0.0001f);
    return {dx / length, dy / length};
}

}  // namespace

Jellyfish::Jellyfish(Vec2 position, float size, std::mt19937& random)
    : position_(position),
      size_(size),
      angle_((random01(random) - 0.5f) * 0.6f),
      pulse_(random01(random) * kTau) {
    for (int i = 0; i < kTentacleCount; ++i) {
        const float anchor = static_cast<float>(i) / (kTentacleCount - 1) * 2 - 1;
        const int count = static_cast<int>(28 + random01(random) * 26);
        const float strength = 0.5f + random01(random) * 0.5f;
        tentacles_.push_back(makeStrand(anchor, count, strength, random));
    }
    for (int i = 0; i < kArmCount; ++i) {
        const float anchor = static_cast<float>(i) / (kArmCount - 1) * 2 - 1;
        arms_.push_back(makeStrand(anchor, kArmNodes, 1, random));
    }
}

Jellyfish::Strand Jellyfish::makeStrand(float anchor, int count, float strength,
                                        std::mt19937& random) const {
    Strand strand{anchor, random01(random) * kTau, strength, {}};
    for (int i = 0; i < count; ++i) {
        strand.nodes.push_back({position_.x, position_.y + i * 6 * size_});
    }
    return strand;
}

void Jellyfish::update(double time, float dt, Vec2 bounds, std::mt19937& random) {
    pulse_ = std::fmod(pulse_ + dt * 1.5f, kTau);
    steer(dt, bounds, random);
    swim(dt);
    trail(tentacles_, {0.36f, -6, 6, 0.7f, 0.45f}, time);
    trail(arms_, {0.16f, -8, 6, 0.4f, 0.35f}, time);
}

// 気まぐれに向きを変え、端に近づいたら内側を向く。
void Jellyfish::steer(float dt, Vec2 bounds, std::mt19937& random) {
    wanderTime_ -= dt;
    if (wanderTime_ < 0) {
        wanderAngle_ = (random01(random) - 0.5f) * 2.2f;
        wanderTime_ = 3 + random01(random) * 4;
    }

    constexpr float kMargin = 160;
    Vec2 inward;
    if (position_.x < kMargin) inward.x = 1;
    if (position_.x > bounds.x - kMargin) inward.x = -1;
    if (position_.y < kMargin) inward.y = 1;
    if (position_.y > bounds.y - kMargin * 0.6f) inward.y = -1;

    const bool nearEdge = inward.x != 0 || inward.y != 0;
    const float target = nearEdge ? std::atan2(inward.x, -inward.y) : wanderAngle_;
    angle_ += std::remainder(target - angle_, kTau) * dt * 0.6f;
}

// 傘が縮んだときだけ前に進み、あとは惰性で漂いながら少しずつ沈む。
void Jellyfish::swim(float dt) {
    const float thrust = contraction() * 120 * size_ * dt;
    velocity_.x += std::sin(angle_) * thrust;
    velocity_.y += -std::cos(angle_) * thrust + 5 * size_ * dt;

    const float damping = std::pow(0.4f, dt);
    velocity_.x *= damping;
    velocity_.y *= damping;
    position_.x += velocity_.x * dt;
    position_.y += velocity_.y * dt;
}

// 根元を傘に固定し、各節を1つ前の節から一定の距離で引きずる。
void Jellyfish::trail(std::vector<Strand>& strands, const Sway& sway, double time) {
    const float forwardX = std::sin(angle_);
    const float forwardY = -std::cos(angle_);
    const float segmentLength = sway.segmentLength * size_;

    for (Strand& strand : strands) {
        strand.nodes[0] = toWorld(strand.anchor * bellWidth() * sway.anchorWidth,
                                  sway.anchorY * size_);
        const size_t count = strand.nodes.size();
        for (size_t i = 1; i < count; ++i) {
            const Vec2 previous = strand.nodes[i - 1];
            Vec2 node = strand.nodes[i];
            const float along = static_cast<float>(i) / count;
            const float swing =
                wave(time, 1.4, strand.phase - i * 0.22f) * sway.amplitude * size_ * along;
            node.x += -forwardY * swing - forwardX * sway.drag * size_;
            node.y += forwardX * swing - forwardY * sway.drag * size_ + 0.25f * size_;

            const Vec2 away = direction(previous, node);
            strand.nodes[i] = {previous.x + away.x * segmentLength,
                               previous.y + away.y * segmentLength};
        }
    }
}

void Jellyfish::draw(LineRenderer& lines, double time) const {
    drawTentacles(lines);
    drawArms(lines, time);
    drawBell(lines, time);
}

void Jellyfish::drawTentacles(LineRenderer& lines) const {
    for (const Strand& strand : tentacles_) {
        const size_t count = strand.nodes.size();
        for (size_t i = 0; i + 1 < count; ++i) {
            const float along = static_cast<float>(i) / count;
            const float fade = 1 - along;
            const float emerge = smoothstep(0, 0.22f, along);
            const Vec2 a = strand.nodes[i];
            const Vec2 b = strand.nodes[i + 1];
            addLine(lines, a, b,
                    (0.05f + 0.42f * fade * fade) * strand.strength * (0.12f + 0.88f * emerge),
                    (0.3f + 0.75f * fade * emerge) * size_);

            // ところどころに短いひげを生やす。
            if (i % 4 == 2 && i > 6) {
                const Vec2 heading = direction(a, b);
                const float whisker = (1.5f + 2 * fade) * size_;
                const Vec2 tip{b.x + (-heading.y + heading.x * 0.6f) * whisker,
                               b.y + (heading.x + heading.y * 0.6f) * whisker};
                addLine(lines, b, tip, (0.04f + 0.25f * fade) * strand.strength, 0.4f * size_);
            }
        }
    }
}

// 口腕は、左右の縁を波打たせてひらひらした帯に見せる。
void Jellyfish::drawArms(LineRenderer& lines, double time) const {
    for (const Strand& strand : arms_) {
        const size_t count = strand.nodes.size();
        for (const float side : {-1.0f, 1.0f}) {
            Vec2 previous;
            for (size_t i = 0; i < count; ++i) {
                const Vec2 along = direction(strand.nodes[i > 0 ? i - 1 : 0],
                                             strand.nodes[std::min(i + 1, count - 1)]);
                const float ruffle = side * wave(time, -2, strand.phase + i * 0.7f) * 4.5f *
                                     size_ * (1 - static_cast<float>(i) / count);
                const Vec2 point{strand.nodes[i].x - along.y * ruffle,
                                 strand.nodes[i].y + along.x * ruffle};
                if (i > 0) {
                    const float progress = static_cast<float>(i - 1) / count;
                    const float fade = 1 - progress;
                    const float emerge = smoothstep(0, 0.3f, progress);
                    addLine(lines, previous, point,
                            (0.05f + 0.28f * fade) * (0.1f + 0.9f * emerge),
                            (0.35f + 0.6f * fade) * size_);
                }
                previous = point;
            }
        }
    }
}

void Jellyfish::drawBell(LineRenderer& lines, double time) const {
    const float width = bellWidth();
    const float height = bellHeight();

    // 大きさの違う傘の輪郭を重ねて、厚みを出す。一番外を濃くし、内側ほど薄くする。
    constexpr int kLayers = 9;
    for (int layer = 0; layer < kLayers; ++layer) {
        const float shrink = 1 - layer * 0.085f;
        const float inward = static_cast<float>(layer - 1) / (kLayers - 2);
        const float alpha = layer == 0 ? 0.46f
                                       : (0.16f - 0.115f * inward) *
                                             (1 + 0.4f * wave(time, 0.7, layer * 1.7f));
        // 左右の端に近づくほど薄くする。輪郭だけは端まで残す。
        const float edge = layer == 0 ? 0.45f : 0.1f;
        const float lineWidth = (layer == 0 ? 0.55f : 0.35f) * size_;
        Vec2 previous;
        for (int i = 0; i <= 36; ++i) {
            const float angle = static_cast<float>(i) / 36 * kPi;
            const float rise = std::max(std::sin(angle), 0.0f);
            const float jitter = wave(time, 1.3, angle * 9 + layer * 2.1f) * 0.6f * size_;
            const Vec2 point = toWorld(-std::cos(angle) * width * shrink,
                                       -std::pow(rise, 0.8f) * height * shrink +
                                           (1 - shrink) * 6 * size_ + jitter);
            if (i > 0) {
                addLine(lines, previous, point, alpha * (edge + (1 - edge) * rise * rise),
                        lineWidth * (0.5f + 0.6f * rise));
            }
            previous = point;
        }
    }

    // 頂点から縁へ下りる筋。2次ベジェ曲線で描く。
    constexpr int kRibs = 24;
    for (int rib = 1; rib < kRibs; ++rib) {
        const float side = -1 + 2 * static_cast<float>(rib) / kRibs;
        const Vec2 top{0, -height * 0.97f};
        const Vec2 control{side * width * 1.02f, -height * 0.62f};
        const Vec2 rim{side * width * 0.99f, size_};
        const float alpha = (0.05f + 0.05f * (1 - std::abs(side))) *
                            (0.8f + 0.2f * wave(time, 0.9, rib * 1.3f));
        Vec2 previous;
        for (int i = 0; i <= 10; ++i) {
            const float t = static_cast<float>(i) / 10;
            const float m = 1 - t;
            const Vec2 point =
                toWorld(m * m * top.x + 2 * m * t * control.x + t * t * rim.x,
                        m * m * top.y + 2 * m * t * control.y + t * t * rim.y);
            if (i > 0) {
                addLine(lines, previous, point,
                        alpha * smoothstep(0, 0.45f, t) * (1 - 0.4f * t * t), 0.3f * size_);
            }
            previous = point;
        }
    }

    // 波打つ縁。
    Vec2 previous;
    for (int i = 0; i <= 56; ++i) {
        const float side = -1 + 2 * static_cast<float>(i) / 56;
        const Vec2 point = toWorld(side * width * 1.03f,
                                   (wave(time, 3, side * 22) * 1.4f + 2) * size_);
        if (i > 0) {
            addLine(lines, previous, point, 0.16f * (1 - side * side * 0.7f), 0.35f * size_);
        }
        previous = point;
    }
}

std::vector<Vec2> Jellyfish::bellOutline() const {
    // 拍動のたびに変わらないよう、開ききった大きさで返す。
    constexpr int kSteps = 16;
    const float c = std::cos(angle_);
    const float s = std::sin(angle_);
    std::vector<Vec2> outline;
    for (int i = 0; i <= kSteps; ++i) {
        const float angle = static_cast<float>(i) / kSteps * kPi;
        const float x = -std::cos(angle) * kBellWidth * size_;
        const float y = -std::sin(angle) * kBellHeight * size_;
        outline.push_back({x * c - y * s, x * s + y * c});
    }
    return outline;
}

// 傘の縮み具合。0 で開ききり、1 で縮みきる。
float Jellyfish::contraction() const {
    const float progress = pulse_ / kTau;
    return progress < 0.22f ? std::sin(progress / 0.22f * kPi) : 0;
}

float Jellyfish::bellWidth() const {
    return kBellWidth * size_ * (1 - 0.24f * contraction());
}

float Jellyfish::bellHeight() const {
    return kBellHeight * size_ * (1 + 0.12f * contraction());
}

// 傘を基準にした座標を、画面上の座標に変換する。
Vec2 Jellyfish::toWorld(float x, float y) const {
    const float c = std::cos(angle_);
    const float s = std::sin(angle_);
    return {position_.x + x * c - y * s, position_.y + x * s + y * c};
}
