
#include <Windows.h>
#include <d3d11.h>
#include <dxgi.h>
#include <atomic>
#include <string>
#include <cstdio>

#include <MinHook.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>

#include "renderer.h"
#include "hooks.h"
#include "logger.h"
#include "localization.h"

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "user32.lib")

Language currentLanguage = Language::Indonesian;

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(
    HWND hWnd,
    UINT msg,
    WPARAM wParam,
    LPARAM lParam);
namespace DIMOD
{
    extern std::atomic<bool> menuOpen;

    using PresentFn = HRESULT(STDMETHODCALLTYPE *)(
        IDXGISwapChain *,
        UINT,
        UINT);

    using ResizeBuffersFn = HRESULT(STDMETHODCALLTYPE *)(
        IDXGISwapChain *,
        UINT,
        UINT,
        UINT,
        DXGI_FORMAT,
        UINT);

    static PresentFn originalPresent = nullptr;
    static ResizeBuffersFn originalResizeBuffers = nullptr;

    static ID3D11Device *gameDevice = nullptr;
    static ID3D11DeviceContext *gameContext = nullptr;
    static ID3D11RenderTargetView *renderTarget = nullptr;

    static IDXGISwapChain *gameSwapChain = nullptr;

    static HWND gameWindow = nullptr;
    static WNDPROC originalWndProc = nullptr;

    static bool imguiInitialized = false;

    // --------------------------------------------------
    // Render target
    // --------------------------------------------------

    static bool CreateRenderTarget(IDXGISwapChain *swapChain)
    {
        ID3D11Texture2D *backBuffer = nullptr;

        HRESULT result = swapChain->GetBuffer(
            0,
            IID_PPV_ARGS(&backBuffer));

        if (FAILED(result))
            return false;

        result = gameDevice->CreateRenderTargetView(
            backBuffer,
            nullptr,
            &renderTarget);

        backBuffer->Release();

        return SUCCEEDED(result);
    }

    static void ReleaseRenderTarget()
    {
        if (renderTarget)
        {
            renderTarget->Release();
            renderTarget = nullptr;
        }
    }

    // --------------------------------------------------
    // Window procedure
    // --------------------------------------------------

    static bool IsInputMessage(UINT message)
    {
        return (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) ||
               (message >= WM_KEYFIRST && message <= WM_KEYLAST) ||
               message == WM_CHAR;
    }

    static LRESULT CALLBACK HookedWndProc(
        HWND window,
        UINT message,
        WPARAM wParam,
        LPARAM lParam)
    {
        if (imguiInitialized)
        {
            ImGui_ImplWin32_WndProcHandler(
                window,
                message,
                wParam,
                lParam);

            if (menuOpen.load() && IsInputMessage(message))
                return 1;
        }

        return CallWindowProcW(
            originalWndProc,
            window,
            message,
            wParam,
            lParam);
    }

    // --------------------------------------------------
    // ImGui initialization
    // --------------------------------------------------

    static bool InitializeImGui(IDXGISwapChain *swapChain)
    {
        Log("Initializing ImGui using game swap chain.");

        DXGI_SWAP_CHAIN_DESC desc{};

        if (FAILED(swapChain->GetDesc(&desc)))
        {
            Log("ERROR: Failed to get game swap chain description.");
            return false;
        }

        gameWindow = desc.OutputWindow;

        if (!gameWindow)
        {
            Log("ERROR: Game window handle is invalid.");
            return false;
        }

        if (FAILED(swapChain->GetDevice(
                IID_PPV_ARGS(&gameDevice))))
        {
            Log("ERROR: Failed to get game D3D11 device.");
            return false;
        }

        gameDevice->GetImmediateContext(&gameContext);

        if (!gameContext)
        {
            Log("ERROR: Failed to get immediate context.");
            gameDevice->Release();
            gameDevice = nullptr;
            return false;
        }

        if (!CreateRenderTarget(swapChain))
        {
            Log("ERROR: Failed to create game render target.");
            gameContext->Release();
            gameDevice->Release();

            gameContext = nullptr;
            gameDevice = nullptr;

            return false;
        }

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();

        ImGuiIO &io = ImGui::GetIO();

        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

        ImGui::StyleColorsDark();

        if (!ImGui_ImplWin32_Init(gameWindow))
        {
            Log("ERROR: ImGui Win32 initialization failed.");

            ReleaseRenderTarget();
            ImGui::DestroyContext();

            gameContext->Release();
            gameDevice->Release();

            gameContext = nullptr;
            gameDevice = nullptr;

            return false;
        }

        if (!ImGui_ImplDX11_Init(gameDevice, gameContext))
        {
            Log("ERROR: ImGui DX11 initialization failed.");

            ImGui_ImplWin32_Shutdown();
            ImGui::DestroyContext();

            ReleaseRenderTarget();

            gameContext->Release();
            gameDevice->Release();

            gameContext = nullptr;
            gameDevice = nullptr;

            return false;
        }

        // Pasang WndProc agar ImGui bisa menerima input.
        SetLastError(0);

        LONG_PTR previousWndProc = SetWindowLongPtrW(
            gameWindow,
            GWLP_WNDPROC,
            reinterpret_cast<LONG_PTR>(HookedWndProc));

        if (previousWndProc == 0 && GetLastError() != 0)
        {
            Log("ERROR: Failed to subclass game window.");

            ImGui_ImplDX11_Shutdown();
            ImGui_ImplWin32_Shutdown();
            ImGui::DestroyContext();

            ReleaseRenderTarget();

            gameContext->Release();
            gameDevice->Release();

            gameContext = nullptr;
            gameDevice = nullptr;

            return false;
        }

        originalWndProc = reinterpret_cast<WNDPROC>(
            previousWndProc);

        gameSwapChain = swapChain;
        gameSwapChain->AddRef();

        imguiInitialized = true;

        Log("ImGui initialized successfully.");
        Log("Game window procedure hooked.");

        return true;
    }

    // --------------------------------------------------
    // Menu
    // --------------------------------------------------

    static void RenderMenu()
    {
        static bool showDemo = false;
        const Translation &text = GetTranslation(currentLanguage);

        ImGui::SetNextWindowSize(
            ImVec2(380.0f, 0.0f),
            ImGuiCond_FirstUseEver);

        ImGui::Begin(
            "DIMOD | Dead Island Definitive Edition",
            nullptr,
            ImGuiWindowFlags_AlwaysAutoResize);

        ImGui::Text("DIMOD runtime is working.");
        ImGui::Separator();

        ImGui::Text("Renderer: DirectX 11");
        ImGui::Text("Hook: IDXGISwapChain::Present");

        ImGui::Spacing();

        if (ImGui::CollapsingHeader(text.player, ImGuiTreeNodeFlags_DefaultOpen))
        {
            bool godMode = IsGodModeEnabled();
            if (ImGui::Checkbox(text.godMode, &godMode)) SetGodModeEnabled(godMode);

            bool infiniteStamina = IsInfiniteStaminaEnabled();
            if (ImGui::Checkbox(text.infiniteStamina, &infiniteStamina)) SetInfiniteStaminaEnabled(infiniteStamina);

            bool infiniteFlashlight = IsInfiniteFlashlightEnabled();
            if (ImGui::Checkbox(text.infiniteFlashlight, &infiniteFlashlight)) SetInfiniteFlashlightEnabled(infiniteFlashlight);

        }
        
        if (ImGui::CollapsingHeader("Misc"))
        {

            if (ImGui::BeginCombo("Language", text.language))
            {
                if (ImGui::Selectable("Bahasa Indonesia", currentLanguage == Language::Indonesian)) currentLanguage = Language::Indonesian;
                if (ImGui::Selectable("English", currentLanguage == Language::English)) currentLanguage = Language::English;

                ImGui::EndCombo();
            }
        }

        ImGui::Separator();

        // ImGui::Checkbox(
        //     "Show ImGui demo window",
        //     &showDemo);

        // if (ImGui::Button("Test button"))
        // {
        //     Log("ImGui test button clicked.");
        // }

        // ImGui::SameLine();

        if (ImGui::Button(text.closeMenu)) menuOpen.store(false);

        ImGui::Separator();

        ImGui::Text(text.pressF1);

        ImGui::End();

        if (showDemo)
            ImGui::ShowDemoWindow(&showDemo);
    }

    // --------------------------------------------------
    // Present hook
    // --------------------------------------------------

    static HRESULT STDMETHODCALLTYPE HookedPresent(
        IDXGISwapChain *swapChain,
        UINT syncInterval,
        UINT flags)
    {
        if (!imguiInitialized)
        {
            InitializeImGui(swapChain);
        }

        if (imguiInitialized && gameSwapChain == swapChain)
        {
            if (menuOpen.load())
            {
                ImGui_ImplDX11_NewFrame();
                ImGui_ImplWin32_NewFrame();

                ImGui::NewFrame();

                // ImGui::GetIO().MouseDrawCursor = true;

                RenderMenu();

                ImGui::Render();

                ID3D11RenderTargetView *oldRTV = nullptr;
                ID3D11DepthStencilView *oldDSV = nullptr;

                gameContext->OMGetRenderTargets(
                    1,
                    &oldRTV,
                    &oldDSV);

                gameContext->OMSetRenderTargets(
                    1,
                    &renderTarget,
                    nullptr);

                ImGui_ImplDX11_RenderDrawData(
                    ImGui::GetDrawData());

                // Kembalikan render target sebelumnya.
                gameContext->OMSetRenderTargets(
                    1,
                    &oldRTV,
                    oldDSV);

                if (oldRTV)
                    oldRTV->Release();

                if (oldDSV)
                    oldDSV->Release();
            }
            else
            {
                // ImGui::GetIO().MouseDrawCursor = false;
            }
        }

        return originalPresent(
            swapChain,
            syncInterval,
            flags);
    }

    // --------------------------------------------------
    // ResizeBuffers hook
    // --------------------------------------------------

    static HRESULT STDMETHODCALLTYPE HookedResizeBuffers(
        IDXGISwapChain *swapChain,
        UINT bufferCount,
        UINT width,
        UINT height,
        DXGI_FORMAT newFormat,
        UINT swapChainFlags)
    {
        const bool isGameSwapChain =
            imguiInitialized && swapChain == gameSwapChain;

        if (isGameSwapChain)
            ReleaseRenderTarget();

        HRESULT result = originalResizeBuffers(
            swapChain,
            bufferCount,
            width,
            height,
            newFormat,
            swapChainFlags);

        if (isGameSwapChain && SUCCEEDED(result))
        {
            if (!CreateRenderTarget(swapChain))
                Log("ERROR: Failed to recreate render target after resize.");
        }

        return result;
    }

    // --------------------------------------------------
    // Install hooks
    // --------------------------------------------------

    static bool InstallRendererHooks(
        void *presentAddress,
        void *resizeAddress)
    {
        MH_STATUS status = MH_CreateHook(
            presentAddress,
            &HookedPresent,
            reinterpret_cast<void **>(&originalPresent));

        if (status != MH_OK)
        {
            Log("ERROR: Failed to create Present hook: " +
                std::to_string(static_cast<int>(status)));

            return false;
        }

        status = MH_CreateHook(
            resizeAddress,
            &HookedResizeBuffers,
            reinterpret_cast<void **>(&originalResizeBuffers));

        if (status != MH_OK)
        {
            Log("ERROR: Failed to create ResizeBuffers hook: " +
                std::to_string(static_cast<int>(status)));

            MH_RemoveHook(presentAddress);
            return false;
        }

        status = MH_EnableHook(MH_ALL_HOOKS);

        if (status != MH_OK)
        {
            Log("ERROR: Failed to enable renderer hooks: " +
                std::to_string(static_cast<int>(status)));

            MH_RemoveHook(presentAddress);
            MH_RemoveHook(resizeAddress);

            return false;
        }

        Log("Present hook installed successfully.");
        Log("ResizeBuffers hook installed successfully.");

        return true;
    }

    // --------------------------------------------------
    // DirectX discovery
    // --------------------------------------------------

    bool InitializeRendererDiscovery()
    {
        Log("Starting DirectX 11 discovery.");

        WNDCLASSEXW wc{};

        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"DIMOD_DX11_Discovery";

        if (!RegisterClassExW(&wc) &&
            GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        {
            Log("ERROR: Failed to register discovery window.");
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
            nullptr);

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

        ID3D11Device *device = nullptr;
        ID3D11DeviceContext *context = nullptr;
        IDXGISwapChain *swapChain = nullptr;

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
            &context);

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
                &context);
        }

        if (FAILED(result))
        {
            Log("ERROR: Dummy DirectX 11 creation failed.");

            DestroyWindow(window);
            UnregisterClassW(wc.lpszClassName, wc.hInstance);

            return false;
        }

        void **vtable = *reinterpret_cast<void ***>(swapChain);

        void *presentAddress = vtable[8];
        void *resizeAddress = vtable[13];

        char message[128]{};

        sprintf_s(
            message,
            "Present address: %p",
            presentAddress);

        Log(message);

        sprintf_s(
            message,
            "ResizeBuffers address: %p",
            resizeAddress);

        Log(message);

        context->Release();
        device->Release();
        swapChain->Release();

        DestroyWindow(window);
        UnregisterClassW(wc.lpszClassName, wc.hInstance);

        if (!presentAddress || !resizeAddress)
        {
            Log("ERROR: Invalid DirectX method addresses.");
            return false;
        }

        Log("DirectX discovery completed.");

        return InstallRendererHooks(
            presentAddress,
            resizeAddress);
    }
}
