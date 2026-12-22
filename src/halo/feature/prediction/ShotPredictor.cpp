#include "ShotPredictor.h"

#include <algorithm>
#include <cmath>

#include "src/halo/api/api.h"

namespace ShotPrediction {

namespace {

constexpr float kMinPitch = -89.0f;
constexpr float kMaxPitch = 89.0f;
constexpr float kConvergeEpsilon = 0.002f;
// 每个真正能开火的 tick 最多四次，避免在 CreateMove 里反复调引擎 seed/spread。
constexpr int kMaxIterations = 4;

struct Direction {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct Basis {
    Direction forward;
    Direction left;
    Direction up;
};

Result Failure(const char* reason) {
    Result result{};
    result.reason = reason;
    return result;
}

// 与社区 angle_vectors_left 相同的基向量约定。roll 固定为 0：
// 预测器只通过 pitch/yaw 反推基础视角，不依赖 roll。
Basis BuildBasis(const Vec3& angles) {
    const float pitch = angles.x * kRadPerDeg;
    const float yaw = angles.y * kRadPerDeg;

    const float sp = std::sin(pitch);
    const float cp = std::cos(pitch);
    const float sy = std::sin(yaw);
    const float cy = std::cos(yaw);

    Basis basis{};
    basis.forward = { cp * cy, cp * sy, -sp };
    basis.left = { sy, -cy, 0.0f };
    basis.up = { sp * cy, sp * sy, cp };
    return basis;
}

Direction Normalize(Direction dir) {
    const float length = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
    if (length <= 1.0e-8f) { return {}; }

    const float inv = 1.0f / length;
    return { dir.x * inv, dir.y * inv, dir.z * inv };
}

// 引擎的子弹方向：forward + left * spread.x + up * spread.y
Direction ShotDirection(const Vec3& baseAngles, float spreadX, float spreadY) {
    const Basis basis = BuildBasis(baseAngles);

    Direction dir{};
    dir.x = basis.forward.x + basis.left.x * spreadX + basis.up.x * spreadY;
    dir.y = basis.forward.y + basis.left.y * spreadX + basis.up.y * spreadY;
    dir.z = basis.forward.z + basis.left.z * spreadX + basis.up.z * spreadY;
    return Normalize(dir);
}

Vec3 DirectionAngles(const Direction& dir) {
    const float horizontal = std::sqrt(dir.x * dir.x + dir.y * dir.y);

    Vec3 angles{};
    angles.x = std::atan2(-dir.z, horizontal) * kDegPerRad;
    angles.y = std::atan2(dir.y, dir.x) * kDegPerRad;
    angles.z = 0.0f;
    return angles;
}

bool IsFinite(const Direction& dir) {
    return std::isfinite(dir.x) && std::isfinite(dir.y) && std::isfinite(dir.z);
}

Result Success(const Vec3& baseAngles, std::uint32_t seed, float spreadX, float spreadY) {
    Vec3 punch{};
    if (!GetAimPunch(punch)) { return Failure("no aim punch"); }

    const Vec3 silent{
        baseAngles.x - punch.x,
        NormalizeYaw(baseAngles.y - punch.y),
        NormalizeYaw(-punch.z),
    };

    if (!std::isfinite(silent.x) || silent.x < kMinPitch || silent.x > kMaxPitch) {
        return Failure("pitch range");
    }

    const Direction finalDir = ShotDirection(baseAngles, spreadX, spreadY);

    Result result{};
    result.valid = true;
    result.reason = "ok";
    result.compensatedAngles = baseAngles;
    result.silentAngles = silent;
    result.spreadX = spreadX;
    result.spreadY = spreadY;
    result.seed = seed;
    result.finalDirection = { finalDir.x, finalDir.y, finalDir.z };
    return result;
}

} // namespace

Result Predict(const Vec3& targetAngles, int tick) {
    if (tick <= 0) { return Failure("tick"); }

    const Vec3 target{
        std::clamp(targetAngles.x, kMinPitch, kMaxPitch),
        NormalizeYaw(targetAngles.y),
        0.0f,
    };

    WeaponShotState state{};
    if (!GetWeaponShotState(state)) { return Failure("no weapon"); }
    if (!state.seedSynchronized) { return Failure("seed sync"); }

    // 目标方向不动，反推基础视角：
    //   目标方向 = normalize(forward(base) + left(base) * sx + up(base) * sy)
    // 先按目标方向猜 base，再用实际方向与目标方向的角误差迭代修正。
    // 每轮 seed 都由当前 base 重新生成，所以收敛时服务端拿到的就是这组 spread。
    Vec3 base = target;

    for (int iteration = 0; iteration < kMaxIterations; ++iteration) {
        std::uint32_t seed = 0;
        if (!GetSpreadSeed(base, tick, seed)) { return Failure("seed"); }

        float spreadX = 0.0f;
        float spreadY = 0.0f;
        if (!CalculateSpread(seed, state, spreadX, spreadY)) { return Failure("spread"); }

        const Direction dir = ShotDirection(base, spreadX, spreadY);
        if (!IsFinite(dir)) { return Failure("spread"); }

        const Vec3 actual = DirectionAngles(dir);
        const float pitchError = target.x - actual.x;
        const float yawError = YawDelta(actual.y, target.y);

        if (std::fabs(pitchError) <= kConvergeEpsilon &&
            std::fabs(yawError) <= kConvergeEpsilon) {
            return Success(base, seed, spreadX, spreadY);
        }

        base.x += pitchError;
        base.y = NormalizeYaw(base.y + yawError);

        if (!std::isfinite(base.x) || base.x < kMinPitch || base.x > kMaxPitch) {
            return Failure("pitch range");
        }
    }

    return Failure("no converge");
}

} // namespace ShotPrediction
