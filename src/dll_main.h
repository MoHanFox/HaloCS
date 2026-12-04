#pragma once

#include <windows.h>
#include <d3d11.h>

// Present 原型
using Present = HRESULT (__stdcall*)(IDXGISwapChain* _this, UINT, UINT);

// 挂钩
extern void* orign_present_ptr;
void create();
long __stdcall halo_present(IDXGISwapChain* _this, UINT a, UINT b);
HRESULT remove(IDXGISwapChain* _this, UINT a, UINT b);

// 3D11 for ImGUI
extern ID3D11DeviceContext* g_DeviceContext;
extern ID3D11RenderTargetView* g_DeviceView;

// 面板里点了卸载按钮后置位
extern bool unload_requested;

// 绘制菜单（menuBase.cpp）
void RenderMenu();
