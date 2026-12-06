#include <string>
#include <cstdio>
#include <Windows.h>
#include <d3d11.h>
#include <dxgi.h>

#include "renderer.h"
#include "logger.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

namespace DIMOD
{
    bool InitializeRendererDiscovery()
    {
        Log("Starting DirectX 11 discovery.");

        // Window sementara untuk membuat dummy swap chain.
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"DIMOD_DX11_Discovery";

        if (!RegisterClassExW(&wc) &&
            GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        {
            Log("ERROR: Failed to register discovery window class.");
            return false;
        }

        HWND window = CreateWindowExW(
            0,
            wc.lpszClassName,
            L"DIMOD Discovery",
            WS_OVERLAPPEDWINDOW,
            0, 0, 100, 100,
            nullptr,
            nullptr,
            wc.hInstance,
            nullptr
        );

        if (!window)
        {
            Log("ERROR: Failed to create discovery window.");
            return false;
        }

        DXGI_SWAP_CHAIN_DESC desc{};
        desc.BufferCount = 1;
        desc.BufferDesc.Width = 100;
        desc.BufferDesc.Height = 100;
        desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        desc.OutputWindow = window;
        desc.SampleDesc.Count = 1;
        desc.Windowed = TRUE;
        desc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        ID3D11Device* device = nullptr;
        ID3D11DeviceContext* context = nullptr;
        IDXGISwapChain* swapChain = nullptr;

        D3D_FEATURE_LEVEL featureLevel{};

        HRESULT result = D3D11CreateDeviceAndSwapChain(
            nullptr,
            D3D_DRIVER_TYPE_HARDWARE,
            nullptr,
            0,
            nullptr,
            0,
            D3D11_SDK_VERSION,
            &desc,
            &swapChain,
            &device,
            &featureLevel,
            &context
        );

        // Fallback jika hardware device tidak tersedia.
        if (FAILED(result))
        {
            result = D3D11CreateDeviceAndSwapChain(
                nullptr,
                D3D_DRIVER_TYPE_WARP,
                nullptr,
                0,
                nullptr,
                0,
                D3D11_SDK_VERSION,
                &desc,
                &swapChain,
                &device,
                &featureLevel,
                &context
            );
        }

        if (FAILED(result))
        {
            Log(
                "ERROR: Failed to create dummy DirectX 11 swap chain. HRESULT: " +
                std::to_string(static_cast<unsigned long>(result))
            );

            DestroyWindow(window);
            UnregisterClassW(wc.lpszClassName, wc.hInstance);
            return false;
        }

        // IDXGISwapChain::Present berada pada slot vtable ke-8.
        void** vtable = *reinterpret_cast<void***>(swapChain);

        void* presentAddress = vtable[8];

        char message[128]{};

        sprintf_s(
            message,
            "DirectX 11 Present address discovered: %p",
            presentAddress
        );

        Log(message);

        // Bersihkan seluruh objek dummy.
        context->Release();
        device->Release();
        swapChain->Release();

        DestroyWindow(window);
        UnregisterClassW(wc.lpszClassName, wc.hInstance);

        Log("DirectX 11 discovery completed.");

        return presentAddress != nullptr;
    }
}
