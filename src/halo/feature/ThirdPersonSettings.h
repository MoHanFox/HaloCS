//
// 第三人称相机设置。菜单写，ViewHook 每帧读。
// 单独放一个头：渲染钩子不该被 UI 头文件拖进来。
//

#ifndef HALOFORCS2_THIRDPERSON_SETTINGS_H
#define HALOFORCS2_THIRDPERSON_SETTINGS_H

struct ThirdPersonSettings {
    bool enabled = false;       // 打开第三人称
    float distance = 150.0f;    // 往后拉多少单位
    float height = 0.0f;        // 相对眼睛抬高/压低
};

// inline：这个头会被好几个 TU 包含，必须合并成一份
inline ThirdPersonSettings g_thirdPerson{};

#endif //HALOFORCS2_THIRDPERSON_SETTINGS_H
