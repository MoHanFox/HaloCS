cmake_minimum_required(VERSION 3.20)

project(HaloForCS2 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 没有指定构建类型时默认 Release。MSVC 多配置构建不受影响。
if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# ---------------------------------------------------------------------------
# 第三方依赖路径
# ---------------------------------------------------------------------------
set(IMGUI_DIR       "${CMAKE_CURRENT_SOURCE_DIR}/src/supports/imGUI")
set(IMGUI_IMPL_DIR  "${IMGUI_DIR}/impl")
set(MINHOOK_DIR     "${CMAKE_CURRENT_SOURCE_DIR}/src/supports/minHook_debug_x64")

# ---------------------------------------------------------------------------
# ImGui
# ---------------------------------------------------------------------------
add_library(HaloForCS2 SHARED
        src/dll_main.cpp
        src/dll_main.h

        # Halo 自家模块
        src/halo/haloCS.cpp
        src/halo/haloCS.h
        src/halo/api/api.cpp
        src/halo/api/api.h
        src/halo/api/interface/Input.h
        src/halo/feature/IModule.h
        src/halo/feature/ModuleManager.cpp
        src/halo/feature/ModuleManager.h
        src/halo/hook/IHook.h
        src/halo/utils/memory/PatternScan.cpp
        src/halo/utils/memory/PatternScan.h
        src/halo/utils/math/Math.h
        src/halo/hook/HookManager.cpp
        src/halo/hook/HookManager.h
        src/halo/hook/hooks/render/PresentHook.cpp
        src/halo/hook/hooks/render/PresentHook.h
        src/halo/hook/hooks/input/RawInputHook.cpp
        src/halo/hook/hooks/input/RawInputHook.h
        src/halo/menu/Menu.cpp
        src/halo/menu/InputCancel/cursor.cpp
        src/halo/menu/InputCancel/cursor.h
        src/halo/menu/InputCancel/keybind.cpp
        src/halo/menu/InputCancel/keybind.h

        # ImGui 核心
        ${IMGUI_DIR}/imgui.cpp
        ${IMGUI_DIR}/imgui_draw.cpp
        ${IMGUI_DIR}/imgui_tables.cpp
        ${IMGUI_DIR}/imgui_widgets.cpp

        # ImGui 后端（Win32 窗口 + D3D11 渲染）
        ${IMGUI_IMPL_DIR}/imgui_impl_win32.cpp
        ${IMGUI_IMPL_DIR}/imgui_impl_dx11.cpp
        src/halo/hook/hooks/player/CreateMoveHook.cpp
        src/halo/hook/hooks/player/CreateMoveHook.h
        src/halo/hook/hooks/player/WriteSubtickHook.cpp
        src/halo/hook/hooks/player/WriteSubtickHook.h
        src/halo/hook/hooks/player/SerializeHook.cpp
        src/halo/hook/hooks/player/SerializeHook.h
        src/halo/hook/hooks/render/ViewHook.cpp
        src/halo/hook/hooks/render/ViewHook.h
        src/halo/feature/ThirdPersonSettings.h
        src/halo/feature/modules/combot/AimBot.cpp
        src/halo/feature/prediction/ShotPredictor.cpp
        src/halo/feature/prediction/ShotPredictor.h
)

target_include_directories(HaloForCS2 PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${IMGUI_DIR}
        ${IMGUI_IMPL_DIR}
        ${MINHOOK_DIR}/include
)

target_compile_definitions(HaloForCS2 PRIVATE
        NOMINMAX
        WIN32_LEAN_AND_MEAN
)

# 只对自己写的源码开严格警告，避免被 ImGui 的警告刷屏
set_source_files_properties(src/dll_main.cpp PROPERTIES
        COMPILE_OPTIONS "-Wall"
)

# ---------------------------------------------------------------------------
# 链接
#   * MinHook 用静态库：注入到别的进程时不必再附带 MinHook.x64.dll
#   * d3d11 / dxgi：D3D11CreateDeviceAndSwapChain、GetBuffer 等
#   * dwmapi    ：imgui_impl_win32 需要（MinGW 下必须显式链接）
# ---------------------------------------------------------------------------
target_link_libraries(HaloForCS2 PRIVATE
        ${MINHOOK_DIR}/lib/libMinHook.x64.a
        d3d11
        dxgi
        d3dcompiler_47   # imgui_impl_dx11 用 D3DCompile 编译着色器
        dwmapi
)

# 静态链接 GCC/C++ 运行库，避免目标进程缺少 libstdc++-6.dll / libgcc_s_seh-1.dll
if (MINGW)
    target_link_options(HaloForCS2 PRIVATE
            -static-libgcc
            -static-libstdc++
    )

    # 这个工具链默认链 msvcrt，但它预编译的 libwinpthread.a 是按 UCRT 构建的，
    # 里面引用了 __intrinsic_setjmpex（只有 UCRT 侧才有），所以直接静态链接会失败。
    # 该符号的实现就是一个纯寄存器保存的叶子函数，从 libucrtapp.a 里取出来补上即可。
    get_filename_component(_mingw_bin "${CMAKE_CXX_COMPILER}" DIRECTORY)
    find_file(_ucrtapp_lib
            NAMES libucrtapp.a
            PATHS "${_mingw_bin}/../x86_64-w64-mingw32/lib"
            NO_DEFAULT_PATH
    )

    set(_shim_dir "${CMAKE_CURRENT_BINARY_DIR}/winpthread-shim")
    set(_shim_obj "${_shim_dir}/__intrinsic_setjmpex.o")

    if (_ucrtapp_lib AND NOT EXISTS "${_shim_obj}")
        file(MAKE_DIRECTORY "${_shim_dir}")
        execute_process(
                COMMAND "${CMAKE_AR}" x "${_ucrtapp_lib}"
                WORKING_DIRECTORY "${_shim_dir}"
                RESULT_VARIABLE _ar_rc
                OUTPUT_QUIET
                ERROR_QUIET)
        file(GLOB _setjmp_objs "${_shim_dir}/*setjmp*.o")
        if (_ar_rc EQUAL 0 AND _setjmp_objs)
            list(GET _setjmp_objs 0 _setjmp_first)
            file(RENAME "${_setjmp_first}" "${_shim_obj}")
        endif ()
    endif ()

    if (EXISTS "${_shim_obj}")
        # 补上 __intrinsic_setjmpex 之后 winpthread 可以静态链，产物不再需要 libwinpthread-1.dll
        # 顺手清掉之前动态链接时留在产物目录里的那份
        file(REMOVE "${CMAKE_CURRENT_BINARY_DIR}/libwinpthread-1.dll")
        target_link_libraries(HaloForCS2 PRIVATE
                "${_shim_obj}"
                -Wl,-Bstatic
                stdc++
                winpthread
                -Wl,-Bdynamic
        )
    else ()
        # 兜底：静态链不上就退回动态链接，并把 libwinpthread-1.dll 拷到产物目录
        message(WARNING "未能从 libucrtapp.a 补上 __intrinsic_setjmpex，libwinpthread 只能动态链接")
        find_file(WINPTHREAD_DLL
                NAMES libwinpthread-1.dll
                PATHS "${_mingw_bin}" "${_mingw_bin}/../x86_64-w64-mingw32/bin"
                NO_DEFAULT_PATH
                NO_CACHE
        )
        if (WINPTHREAD_DLL)
            add_custom_command(TARGET HaloForCS2 POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different
                            "${WINPTHREAD_DLL}" "$<TARGET_FILE_DIR:HaloForCS2>/libwinpthread-1.dll"
                    COMMENT "Copying libwinpthread-1.dll next to HaloForCS2.dll"
                    VERBATIM
            )
        else ()
            message(WARNING "未找到 libwinpthread-1.dll，注入前请手动把它放到 HaloForCS2.dll 同目录")
        endif ()
    endif ()
endif ()

# 去掉 MinGW 默认的 lib 前缀，直接产出 HaloForCS2.dll
set_target_properties(HaloForCS2 PROPERTIES
        PREFIX ""
        OUTPUT_NAME "HaloForCS2"
)
