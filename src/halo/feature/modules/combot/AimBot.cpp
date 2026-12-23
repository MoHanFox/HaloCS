//
// Created by MOHAN on 2026/12/6.
//
#include <imgui.h>
#include <windows.h>
#include <cmath>
#include <mutex>

#include "src/halo/api/api.h"
#include "src/halo/api/interface/Input.h"
#include "src/halo/feature/IModule.h"
#include "src/halo/feature/prediction/ShotPredictor.h"
#include "src/halo/menu/InputCancel/keybind.h"
#include "src/halo/utils/math/Math.h"


class AimBotTest : public IModule {
public:
    AimBotTest() : IModule("AimBotTest") {}

    bool NeedsSerialize() const override { return enabled && silent && wantAim; }
    bool NeedsWriteSubtick() const override { return enabled && silent && wantAim; }

    void OnWriteSubtick(IInputState* state) override {
        if (!silent || !wantAim || !state) { return; }

        // WriteSubtickFromEntry 即将把这份状态拷进 CCSGOInputHistoryEntryPB。
        // 在这里写，引擎接下来生成的输入历史就是静默瞄准角度。
        state->pitch = aimPitch;
        state->yaw = aimYaw;
        if (aimHasRoll) { state->roll = aimRoll; }
    }

    void OnTick(ICCSGOInput* input, ICUserCmd* cmd, EventType event) override {
        if (event == EventType::PRE) { ApplyAim(input, cmd); return; }

        // POST：先记下这一 tick 的真实视角，再还原改动，最后处理非静默
        if (auto* angles = cmd ? cmd->viewAngles() : nullptr) {
            curPitch = angles->x;
            curYaw = angles->y;
        }

        RestoreInputState();

        if (!silent && wantAim) {
            if (auto* angles = cmd ? cmd->viewAngles() : nullptr) {
                angles->x = aimPitch;
                angles->y = aimYaw;
                if (aimHasRoll) { angles->z = aimRoll; }
            }
        }
    }

    void OnRender() override {
        ImGui::Begin("AimBotTest Setting");

        ImGui::Checkbox("Enable", &enabled);
        ImGui::SameLine();
        ImGui::Checkbox("Silent", &silent);
        ImGui::SameLine();
        ImGui::Checkbox("Prediction", &prediction);

        ImGui::Checkbox("Pred ray 0.5s", &showPredictionRay);
        ImGui::SameLine();
        ImGui::Checkbox("Target ray", &showTargetRay);

        ImGui::Checkbox("Key trigger", &requireKey);
        ImGui::SameLine();
        ImGui::Checkbox("Fire only", &fireOnly);

        ImGui::SliderFloat("FOV", &fovLimit, 1.0f, 360.0f, "%.0f deg");
        ImGui::SliderFloat("Smooth", &smooth, 0.05f, 1.0f, "%.2f");

        // 不需要按键时，瞄准键没有意义，置灰
        ImGui::BeginDisabled(!requireKey);

        char name[16] = {};
        KeyBindName(aimKey, name, sizeof(name));
        ImGui::Text("Aim key: [%s]", name);
        ImGui::SameLine();
        if (ImGui::Button(KeyBindIsCapturing(this) ? "Press..." : "Bind")) { KeyBindBegin(this); }

        const int captured = KeyBindTake(this);
        if (captured != 0) { aimKey = captured; }

        ImGui::EndDisabled();

        ImGui::End();

        DrawTargetRay();
        DrawPredictionRay();
    }

private:
    // PRE：这一 tick 的输入历史还没被消费，改它就等于改服务端要看到的角度
    void ApplyAim(ICCSGOInput* input, ICUserCmd* userCmd) {
        wantAim = false;
        aimHasRoll = false;

        const bool attackHeld = IsAttackHeld(userCmd);
        const bool keyHeld = !requireKey || (GetAsyncKeyState(aimKey) & 0x8000) != 0;
        if (!attackHeld || !keyHeld) { lockedSlot = 0; }

        if (!enabled || !input) { return; }
        if (!keyHeld) { return; }
        if (fireOnly && !(GetAsyncKeyState(VK_LBUTTON) & 0x8000)) { return; }

        // 用这一 tick 的实时视角，而不是上一 tick POST 留下的值。
        float livePitch = curPitch;
        float liveYaw = curYaw;
        if (GetLocalViewAngles(livePitch, liveYaw)) {
            curPitch = livePitch;
            curYaw = liveYaw;
        }

        // 开火期间锁定当前目标；目标死亡或无效时，FindTarget 会在同一 tick 选下一个。
        if (!FindTarget(attackHeld)) {
            ClearTargetRay();
            return;
        }
        UpdateTargetRay();

        const Vec3 desired{ targetPitch, targetYaw, 0.0f };
        bool predicted = false;
        Vec3 predictedDirection{};

        if (prediction && attackHeld) {
            int tick = 0;
            if (userCmd && userCmd->base()) { tick = userCmd->base()->client_tick; }
            if (tick <= 0) { tick = GetLocalTickBase() + 1; }

            // 引擎可能为 subtick 重跑同一条命令；同一 tick、同一目标时复用
            // 预测结果，避免把 seed/spread 引擎调用重复打很多遍。
            const bool sameTick = (tick == cachedPredictionTick);
            const bool sameTarget = sameTick && cachedPredictionValid
                    && std::fabs(targetPitch - cachedTargetPitch) < 0.01f
                    && std::fabs(YawDelta(cachedTargetYaw, targetYaw)) < 0.01f;

            if (sameTarget) {
                aimPitch = cachedSilentPitch;
                aimYaw = cachedSilentYaw;
                aimRoll = cachedSilentRoll;
                aimHasRoll = true;
                predictedDirection = cachedPredictedDirection;
                predicted = true;
            } else if (IsWeaponReadyToFire(tick) && GetTickCount64() >= predictionRetryAt) {
                static LARGE_INTEGER frequency{};
                if (frequency.QuadPart == 0) { QueryPerformanceFrequency(&frequency); }

                LARGE_INTEGER start{};
                LARGE_INTEGER end{};
                QueryPerformanceCounter(&start);
                const auto result = ShotPrediction::Predict(desired, tick);
                QueryPerformanceCounter(&end);

                const double elapsedMs =
                        static_cast<double>(end.QuadPart - start.QuadPart) * 1000.0 /
                        static_cast<double>(frequency.QuadPart);
                if (elapsedMs > kPredictionBudgetMs) {
                    predictionRetryAt = GetTickCount64() + kPredictionBackoffMs;
                }

                if (result.valid) {
                    aimPitch = result.silentAngles.x;
                    aimYaw = result.silentAngles.y;
                    aimRoll = result.silentAngles.z;
                    aimHasRoll = true;
                    predictedDirection = result.finalDirection;
                    predicted = true;

                    cachedPredictionTick = tick;
                    cachedTargetPitch = targetPitch;
                    cachedTargetYaw = targetYaw;
                    cachedSilentPitch = aimPitch;
                    cachedSilentYaw = aimYaw;
                    cachedSilentRoll = aimRoll;
                    cachedPredictedDirection = predictedDirection;
                    cachedPredictionValid = true;
                }
            }
        }

        if (!predicted) {
            // 预测关闭或当前这一发无法对齐 seed 时，退回原来的平滑瞄准。
            // 预测模式仍然要扣掉 aim punch，否则后坐力会让子弹重新跟到镜头上。
            aimPitch = curPitch + (targetPitch - curPitch) * smooth;
            aimYaw = curYaw + YawDelta(curYaw, targetYaw) * smooth;

            if (prediction) {
                Vec3 punch{};
                if (GetAimPunch(punch)) {
                    aimPitch -= punch.x;
                    aimYaw -= punch.y;
                    aimRoll = NormalizeYaw(-punch.z);
                    aimHasRoll = true;
                }
            }
        }
        wantAim = true;

        if (predicted) {
            PredictedRay ray{};
            ray.valid = true;
            ray.origin = localEye;
            ray.direction = predictedDirection;
            ray.expireAt = GetTickCount64() + kRayLifetimeMs;

            std::lock_guard<std::mutex> lock(rayMutex);
            predictedRay = ray;
        }

        // 静默：把角度写进输入历史，服务端按它判定，本地镜头不动
        if (!silent) { return; }

        if (IInputState* inputHistory = GetInputState(input)) {
            savedEntry = inputHistory;
            savedPitch = inputHistory->pitch;
            savedYaw = inputHistory->yaw;
            savedRoll = inputHistory->roll;

            inputHistory->pitch = aimPitch;
            inputHistory->yaw = aimYaw;
            if (aimHasRoll) { inputHistory->roll = aimRoll; }
        }
    }

    static bool IsAttackHeld(const ICUserCmd* userCmd) {
        if (userCmd) {
            if ((userCmd->buttonState.held & ::cmd::IN_ATTACK) != 0) { return true; }

            auto* buttons = userCmd->sendButtons();
            if (buttons && (buttons->held & ::cmd::IN_ATTACK) != 0) { return true; }
        }

        return (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
    }

    void RestoreInputState() {
        if (!savedEntry) { return; }

        savedEntry->pitch = savedPitch;
        savedEntry->yaw = savedYaw;
        savedEntry->roll = savedRoll;
        savedEntry = nullptr;
    }

    static bool WorldToScreen(const float* m, const Vec3& point, const ImVec2& size, ImVec2& out) {
        // CS2 的 ViewMatrix 把平移放在最后一行，w 用 m[12..15]。
        const float w = m[12] * point.x + m[13] * point.y + m[14] * point.z + m[15];
        if (w <= 0.01f) { return false; }

        const float x = m[0] * point.x + m[1] * point.y + m[2] * point.z + m[3];
        const float y = m[4] * point.x + m[5] * point.y + m[6] * point.z + m[7];

        out.x = size.x * 0.5f * (1.0f + x / w);
        out.y = size.y * 0.5f * (1.0f - y / w);
        return std::isfinite(out.x) && std::isfinite(out.y);
    }

    void ClearTargetRay() {
        std::lock_guard<std::mutex> lock(rayMutex);
        targetRay.valid = false;
    }

    void UpdateTargetRay() {
        TargetRay ray{};
        ray.valid = true;
        ray.origin = localEye;
        ray.point = selectedTargetPoint;
        ray.expireAt = GetTickCount64() + kTargetRayLifetimeMs;

        std::lock_guard<std::mutex> lock(rayMutex);
        targetRay = ray;
    }

    // 这条线只负责标出当前选中的目标，不参与预测射线的方向计算。
    void DrawTargetRay() {
        if (!showTargetRay) { return; }

        TargetRay ray{};
        {
            std::lock_guard<std::mutex> lock(rayMutex);
            ray = targetRay;
        }

        const ULONGLONG now = GetTickCount64();
        if (!ray.valid || now >= ray.expireAt) { return; }

        float matrix[16]{};
        if (!GetViewMatrix(matrix)) { return; }

        const ImVec2 size = ImGui::GetIO().DisplaySize;
        if (size.x <= 0.0f || size.y <= 0.0f) { return; }

        ImVec2 targetScreen{};
        if (!WorldToScreen(matrix, ray.point, size, targetScreen)) { return; }

        const ImVec2 startScreen{ size.x * 0.5f, size.y * 0.5f };
        auto* drawList = ImGui::GetBackgroundDrawList();
        drawList->AddLine(startScreen, targetScreen, IM_COL32(255, 80, 80, 200), 1.5f);
        drawList->AddCircleFilled(targetScreen, 4.0f, IM_COL32(255, 80, 80, 230));
    }

    void DrawPredictionRay() {
        if (!showPredictionRay) { return; }

        PredictedRay ray{};
        {
            std::lock_guard<std::mutex> lock(rayMutex);
            ray = predictedRay;
        }

        const ULONGLONG now = GetTickCount64();
        if (!ray.valid || now >= ray.expireAt) { return; }

        float matrix[16]{};
        if (!GetViewMatrix(matrix)) { return; }

        const ImVec2 size = ImGui::GetIO().DisplaySize;
        if (size.x <= 0.0f || size.y <= 0.0f) { return; }

        // 终点由“静默写入角度 + aim punch + 预计 spread”得到的方向延伸，
        // 不使用敌人的已知坐标，避免把预测射线画成必然命中目标的假线。
        const Vec3 nearPoint{
            ray.origin.x + ray.direction.x * kRayStartDistance,
            ray.origin.y + ray.direction.y * kRayStartDistance,
            ray.origin.z + ray.direction.z * kRayStartDistance,
        };
        const Vec3 end{
            ray.origin.x + ray.direction.x * kRayLength,
            ray.origin.y + ray.direction.y * kRayLength,
            ray.origin.z + ray.direction.z * kRayLength,
        };

        // 眼位本身就在相机原点上，投影会退化；从视线前方 32 单位开始画。
        ImVec2 startScreen{ size.x * 0.5f, size.y * 0.5f };
        ImVec2 endScreen{};
        WorldToScreen(matrix, nearPoint, size, startScreen);
        if (!WorldToScreen(matrix, end, size, endScreen)) { return; }

        auto* drawList = ImGui::GetBackgroundDrawList();
        constexpr ImU32 color = IM_COL32(255, 220, 40, 210);
        drawList->AddLine(startScreen, endScreen, color, 2.0f);
        drawList->AddCircleFilled(endScreen, 4.0f, color);
    }

    bool AimAtPawn(client::C_BaseEntity* pawn, const Vec3& eye, float& pitch, float& yaw,
                   Vec3& pointOut) {
        Vec3 origin{};
        if (!GetEntityOrigin(pawn, origin)) { return false; }

        const Vec3 point{ origin.x, origin.y, origin.z + kHeadHeight };
        AngleTo(eye, point, pitch, yaw);
        pointOut = point;
        return true;
    }

    bool FindTarget(bool keepLocked) {
        auto* local = GetLocalPlayer();
        if (!local) {
            lockedSlot = 0;
            return false;
        }

        Vec3 eye{};
        if (!GetEntityEyePosition(local, eye)) {
            Vec3 localOrigin{};
            if (!GetEntityOrigin(local, localOrigin)) {
                lockedSlot = 0;
                return false;
            }
            eye = { localOrigin.x, localOrigin.y, localOrigin.z + kEyeHeight };
        }
        localEye = eye;
        const int localTeam = GetEntityTeam(local);

        // 开火期间如果当前目标还活着，继续锁死它；死亡/无效就掉到下面选下一个。
        if (keepLocked && lockedSlot > 0) {
            auto* locked = GetPlayerPawn(lockedSlot);
            if (locked && locked != local && IsEntityAlive(locked) &&
                GetEntityTeam(locked) != localTeam &&
                AimAtPawn(locked, eye, targetPitch, targetYaw, selectedTargetPoint)) {
                return true;
            }
            lockedSlot = 0;
        }

        float bestFov = fovLimit;
        bool found = false;
        int bestSlot = 0;
        Vec3 bestPoint{};

        for (int slot = 1; slot <= kMaxPlayerSlots; ++slot) {
            auto* pawn = GetPlayerPawn(slot);
            if (!pawn || pawn == local) { continue; }
            if (!IsEntityAlive(pawn)) { continue; }
            if (GetEntityTeam(pawn) == localTeam) { continue; }

            float pitch = 0.0f;
            float yaw = 0.0f;
            Vec3 point{};
            if (!AimAtPawn(pawn, eye, pitch, yaw, point)) { continue; }

            const float diff = std::sqrt(YawDelta(curYaw, yaw) * YawDelta(curYaw, yaw)
                                          + (pitch - curPitch) * (pitch - curPitch));
            if (diff >= bestFov) { continue; }

            bestFov = diff;
            targetPitch = pitch;
            targetYaw = yaw;
            bestPoint = point;
            bestSlot = slot;
            found = true;
        }

        if (found) { selectedTargetPoint = bestPoint; }
        lockedSlot = found ? bestSlot : 0;
        return found;
    }

    struct PredictedRay {
        bool valid = false;
        Vec3 origin{};
        Vec3 direction{};
        ULONGLONG expireAt = 0;
    };

    struct TargetRay {
        bool valid = false;
        Vec3 origin{};
        Vec3 point{};
        ULONGLONG expireAt = 0;
    };

    bool enabled = false;
    bool silent = true;                 // 默认走静默
    bool prediction = false;            // 下一发散布/后坐力补偿，仅静默模式生效
    bool showPredictionRay = true;
    bool showTargetRay = true;
    bool requireKey = true;             // 是否必须按住瞄准键
    // 默认只在开火那一 tick 改：平时保持真实角度，客户端和服务端不产生分歧
    bool fireOnly = true;
    int aimKey = VK_XBUTTON2;
    float fovLimit = 12.0f;
    float smooth = 0.35f;

    float curPitch = 0.0f;
    float curYaw = 0.0f;

    // 开火期间锁定的 player slot；目标死亡后由 FindTarget 在同一 tick 切到下一个
    int lockedSlot = 0;
    Vec3 localEye{};
    Vec3 selectedTargetPoint{};

    PredictedRay predictedRay{};
    TargetRay targetRay{};
    std::mutex rayMutex;
    static constexpr ULONGLONG kRayLifetimeMs = 500;
    static constexpr ULONGLONG kTargetRayLifetimeMs = 150;
    static constexpr float kRayStartDistance = 32.0f;
    static constexpr float kRayLength = 4096.0f;

    bool wantAim = false;
    bool aimHasRoll = false;
    float aimPitch = 0.0f;
    float aimYaw = 0.0f;
    float aimRoll = 0.0f;
    float targetPitch = 0.0f;
    float targetYaw = 0.0f;

    // 单次预测超过预算后短暂停掉，避免连续帧被引擎函数拖住。
    static constexpr double kPredictionBudgetMs = 3.0;
    static constexpr ULONGLONG kPredictionBackoffMs = 500;
    ULONGLONG predictionRetryAt = 0;

    // 同一个 tick 内引擎可能重跑命令；缓存预测结果，避免重复调引擎函数。
    int cachedPredictionTick = 0;
    float cachedTargetPitch = 0.0f;
    float cachedTargetYaw = 0.0f;
    bool cachedPredictionValid = false;
    float cachedSilentPitch = 0.0f;
    float cachedSilentYaw = 0.0f;
    float cachedSilentRoll = 0.0f;
    Vec3 cachedPredictedDirection{};

    // PRE 改过的那条输入历史，POST 还原
    IInputState* savedEntry = nullptr;
    float savedPitch = 0.0f;
    float savedYaw = 0.0f;
    float savedRoll = 0.0f;
};
