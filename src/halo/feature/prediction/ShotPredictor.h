#pragma once

#include <cstdint>

#include "src/halo/utils/math/Math.h"

// 下一发散布/后坐力补偿。
//
// 输入是“希望子弹最终落到目标上的视角”，输出是用该视角反推出来的基础
// 视角：引擎从基础视角出发，加上 aim punch 和随机 spread 后，子弹方向
// 正好指回目标。这样瞄准头部时是把视角主动偏到 spread 的反方向，而不是
// 依赖 roll 抵消或猜落点。
namespace ShotPrediction {

struct Result {
    bool valid = false;

    // 写进 IInputState 的 pitch/yaw/roll。已经扣掉有效 aim punch。
    Vec3 silentAngles{};

    // 反推得到的基础视角（aim punch 生效后的视角，roll 为 0）。
    Vec3 compensatedAngles{};

    float spreadX = 0.0f;
    float spreadY = 0.0f;
    std::uint32_t seed = 0;

    // 静默角度（silentAngles）+ aim punch + 预计 spread 后，子弹真正前进的方向。
    Vec3 finalDirection{};

    const char* reason = "off";
};

// targetAngles: 目标方向，pitch/yaw，roll 通常为 0
// tick: 这一发在服务端被消费时使用的 tick
Result Predict(const Vec3& targetAngles, int tick);

} // namespace ShotPrediction
