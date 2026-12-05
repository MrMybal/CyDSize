#include "app.hpp"
#include "insight_session.hpp"
#include "localization.hpp"
#include "platform.hpp"
#include <cyui/Core.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>
#include <windows.h>
#include <shellapi.h>
#include <d3d11.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <cstdint>
#include <stdexcept>
#include <vector>
#include <fstream>

using Microsoft::WRL::ComPtr;
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
namespace {
ComPtr<ID3D11Device> device;
ComPtr<ID3D11DeviceContext> device_context;
ComPtr<IDXGISwapChain> swap_chain;
ComPtr<ID3D11RenderTargetView> render_target_view;
UINT resize_width=0,resize_height=0;
bool capture_mode=false;
bool create_target() {
    ComPtr<ID3D11Texture2D> back;
    return SUCCEEDED(swap_chain->GetBuffer(0,IID_PPV_ARGS(&back))) && SUCCEEDED(device->CreateRenderTargetView(back.Get(),nullptr,&render_target_view));
}
bool create_device(HWND window) {
    DXGI_SWAP_CHAIN_DESC desc{};
    desc.BufferCount=2;desc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;desc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
    desc.OutputWindow=window;desc.SampleDesc.Count=1;desc.Windowed=TRUE;desc.SwapEffect=DXGI_SWAP_EFFECT_DISCARD;
    const D3D_FEATURE_LEVEL levels[]={D3D_FEATURE_LEVEL_11_0,D3D_FEATURE_LEVEL_10_0};D3D_FEATURE_LEVEL level;
    auto result=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,0,levels,2,D3D11_SDK_VERSION,&desc,&swap_chain,&device,&level,&device_context);
    if(FAILED(result))result=D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,levels,2,D3D11_SDK_VERSION,&desc,&swap_chain,&device,&level,&device_context);
    return SUCCEEDED(result)&&create_target();
}
ComPtr<ID3D11ShaderResourceView> load_logo(HINSTANCE instance) {
    ComPtr<ID3D11ShaderResourceView> view;
    const auto resource = FindResourceW(instance, MAKEINTRESOURCEW(102), RT_RCDATA);
    if (!resource) return view;
    const auto size = SizeofResource(instance, resource);
    const auto handle = LoadResource(instance, resource);
    auto* bytes = static_cast<BYTE*>(LockResource(handle));
    if (!bytes || !size) return view;
    ComPtr<IWICImagingFactory> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> converter;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateStream(&stream)) || FAILED(stream->InitializeFromMemory(bytes, size)) ||
        FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) return view;
    UINT width = 0, height = 0;
    if (FAILED(converter->GetSize(&width, &height)) || !width || !height || width > 4096 || height > 4096) return view;
    std::vector<BYTE> pixels(static_cast<std::size_t>(width) * height * 4);
    if (FAILED(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()), pixels.data()))) return view;
    D3D11_TEXTURE2D_DESC description{};
    description.Width = width; description.Height = height; description.MipLevels = description.ArraySize = 1;
    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM; description.SampleDesc.Count = 1;
    description.Usage = D3D11_USAGE_IMMUTABLE; description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA data{pixels.data(), width * 4, 0};
    ComPtr<ID3D11Texture2D> texture;
    if (SUCCEEDED(device->CreateTexture2D(&description, &data, &texture))) device->CreateShaderResourceView(texture.Get(), nullptr, &view);
    return view;
}
bool save_capture(const std::filesystem::path& path) {
    ComPtr<ID3D11Texture2D> back,staging;
    if(FAILED(swap_chain->GetBuffer(0,IID_PPV_ARGS(&back))))return false;
    D3D11_TEXTURE2D_DESC desc{};back->GetDesc(&desc);desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;desc.MiscFlags=0;
    if(FAILED(device->CreateTexture2D(&desc,nullptr,&staging)))return false;
    device_context->CopyResource(staging.Get(),back.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};if(FAILED(device_context->Map(staging.Get(),0,D3D11_MAP_READ,0,&mapped)))return false;
    std::vector<BYTE> pixels(static_cast<std::size_t>(desc.Width)*desc.Height*4);
    for(UINT y=0;y<desc.Height;++y)memcpy(pixels.data()+static_cast<std::size_t>(y)*desc.Width*4,static_cast<BYTE*>(mapped.pData)+static_cast<std::size_t>(y)*mapped.RowPitch,static_cast<std::size_t>(desc.Width)*4);
    device_context->Unmap(staging.Get(),0);
    ComPtr<IWICImagingFactory> factory;ComPtr<IWICStream> stream;ComPtr<IWICBitmapEncoder> encoder;ComPtr<IWICBitmapFrameEncode> frame;
    if(FAILED(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&factory)))||FAILED(factory->CreateStream(&stream)))return false;
    if(FAILED(stream->InitializeFromFilename(path.c_str(),GENERIC_WRITE))||FAILED(factory->CreateEncoder(GUID_ContainerFormatPng,nullptr,&encoder))||FAILED(encoder->Initialize(stream.Get(),WICBitmapEncoderNoCache)))return false;
    if(FAILED(encoder->CreateNewFrame(&frame,nullptr))||FAILED(frame->Initialize(nullptr))||FAILED(frame->SetSize(desc.Width,desc.Height)))return false;
    WICPixelFormatGUID format=GUID_WICPixelFormat32bppBGRA;
    if(FAILED(frame->SetPixelFormat(&format))||format!=GUID_WICPixelFormat32bppBGRA)return false;
    for(std::size_t i=0;i<pixels.size();i+=4)std::swap(pixels[i],pixels[i+2]);
    return SUCCEEDED(frame->WritePixels(desc.Height,desc.Width*4,static_cast<UINT>(pixels.size()),pixels.data()))&&SUCCEEDED(frame->Commit())&&SUCCEEDED(encoder->Commit());
}
LRESULT WINAPI window_proc(HWND window,UINT message,WPARAM wparam,LPARAM lparam) {
    if(ImGui_ImplWin32_WndProcHandler(window,message,wparam,lparam))return TRUE;
    switch(message){
    case WM_SIZE:if(wparam!=SIZE_MINIMIZED){resize_width=LOWORD(lparam);resize_height=HIWORD(lparam);}return 0;
    case WM_DPICHANGED:{if(!capture_mode&&ImGui::GetCurrentContext())cyui::applyDpi(static_cast<float>(HIWORD(wparam))/96.f);
        const auto* rect=reinterpret_cast<const RECT*>(lparam);SetWindowPos(window,nullptr,rect->left,rect->top,rect->right-rect->left,rect->bottom-rect->top,SWP_NOZORDER|SWP_NOACTIVATE);return 0;}
    case WM_GETMINMAXINFO:{auto* info=reinterpret_cast<MINMAXINFO*>(lparam);info->ptMinTrackSize={960,640};return 0;}
    case WM_SYSCOMMAND:if((wparam&0xfff0)==SC_KEYMENU)return 0;break;
    case WM_DESTROY:PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(window,message,wparam,lparam);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show) {
    cydsize::InsightSession insight;
    CYMCP_INSIGHT_THREAD_NAME("CyDSize/UI");
    CYMCP_INSIGHT_SCOPE("CyDSize/Desktop/Run");
    int count=0;wchar_t** args=CommandLineToArgvW(GetCommandLineW(),&count);
    std::filesystem::path scan_path,capture_path,history_directory,initial_folder,assistant_context;std::string language,theme,view,types,percentage_base;int page=0;
    int explorer_menu=0, desktop_mcp_port=0;
    std::string previous_version;
#ifdef CYDSIZE_UI_PREVIEW
    std::string preview_selection;
    std::filesystem::path preview_providers;
    std::string preview_question;
    bool preview_detect=false;
    bool preview_desktop=false;
    std::filesystem::path preview_input;
#endif
    bool show_map=false,show_details=false,panels_requested=false,start_desktop_mcp=false;
    int capture_width=1440,capture_height=940;
    for(int i=1;i<count;++i){
        const std::wstring option(args[i]);
        if(i+1<count&&option==L"--scan")scan_path=args[++i];
#ifdef CYDSIZE_UI_PREVIEW
        else if(i+1<count&&option==L"--capture-select")preview_selection=cydsize::utf8(args[++i]);
        else if(i+1<count&&option==L"--capture-providers")preview_providers=args[++i];
        else if(i+1<count&&option==L"--capture-ask")preview_question=cydsize::utf8(args[++i]);
        else if(option==L"--capture-detect")preview_detect=true;
        else if(option==L"--capture-desktop")preview_desktop=true;
        else if(i+1<count&&option==L"--capture-input")preview_input=args[++i];
#endif
        else if(i+1<count&&option==L"--assistant-context")assistant_context=args[++i];
        else if(i+1<count&&option==L"--cy-updated-from")previous_version=cydsize::utf8(args[++i]);
        else if(option==L"--desktop-mcp")start_desktop_mcp=true;
        else if(option==L"--desktop-mcp-port"){
            if(++i>=count){LocalFree(args);return 4;}
            wchar_t* end=nullptr;
            const auto port=std::wcstol(args[i],&end,10);
            if(end==args[i]||*end||port<1||port>65535){LocalFree(args);return 4;}
            desktop_mcp_port=static_cast<int>(port);
            start_desktop_mcp=true;
        }
        else if(i+1<count&&option==L"--percentage-base")percentage_base=cydsize::utf8(args[++i]);
        else if(i+1<count&&option==L"--view")view=cydsize::utf8(args[++i]);
        else if(i+1<count&&option==L"--filter-types")types=cydsize::utf8(args[++i]);
        else if(i+1<count&&option==L"--open-folder")initial_folder=args[++i];
        else if(option==L"--register-explorer-menu")explorer_menu=1;
        else if(option==L"--unregister-explorer-menu")explorer_menu=-1;
        else if(i+1<count&&option==L"--capture")capture_path=args[++i];
        else if(i+1<count&&option==L"--lang")language=cydsize::utf8(args[++i]);
        else if(i+1<count&&option==L"--theme")theme=cydsize::utf8(args[++i]);
        else if(i+1<count&&option==L"--page")page=_wtoi(args[++i]);
        else if(i+1<count&&option==L"--history-dir")history_directory=args[++i];
        else if(option==L"--show-map"){show_map=true;panels_requested=true;}
        else if(option==L"--show-details"){show_details=true;panels_requested=true;}
        else if(i+1<count&&option==L"--capture-width")capture_width=std::clamp(_wtoi(args[++i]),960,2560);
        else if(i+1<count&&option==L"--capture-height")capture_height=std::clamp(_wtoi(args[++i]),640,1600);
    }
    LocalFree(args);capture_mode=!capture_path.empty();
    if(capture_mode)_set_error_mode(_OUT_TO_STDERR);
#ifdef CYDSIZE_UI_PREVIEW
    // This test renderer never opens an interactive application window.
    if(!capture_mode||history_directory.empty())return 4;
#endif
    if(explorer_menu){
        try{platform::set_explorer_menu(explorer_menu>0);return 0;}
        catch(...){return 5;}
    }
    AppUpdates updates;
    if(!capture_mode&&assistant_context.empty())updates.start(platform::executable_directory(),std::move(previous_version));
    ImGui_ImplWin32_EnableDpiAwareness();
    const HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOOPENFILEERRORBOX);
    WNDCLASSEXW wc{sizeof(WNDCLASSEXW)};wc.style=CS_CLASSDC;wc.lpfnWndProc=window_proc;wc.hInstance=instance;wc.lpszClassName=L"CyDSizeWindow";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    wc.hIcon=static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXICON),GetSystemMetrics(SM_CYICON),0));
    wc.hIconSm=static_cast<HICON>(LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),0));
    RegisterClassExW(&wc);
    RECT rect{0,0,capture_mode?capture_width:assistant_context.empty()?1440:1040,capture_mode?capture_height:assistant_context.empty()?940:820};AdjustWindowRectEx(&rect,WS_OVERLAPPEDWINDOW,FALSE,0);
    HWND window=CreateWindowW(wc.lpszClassName,L"CyDSize - Disk Space Analyzer",WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,CW_USEDEFAULT,rect.right-rect.left,rect.bottom-rect.top,nullptr,nullptr,instance,nullptr);
    if(!window||!create_device(window)){
        MessageBoxW(nullptr,language=="fr"?L"Impossible d’initialiser Direct3D 11.":L"Cannot initialize Direct3D 11.",L"CyDSize",MB_OK|MB_ICONERROR);if(window)DestroyWindow(window);if(SUCCEEDED(com))CoUninitialize();return 1;
    }
    if(!capture_mode){ShowWindow(window,show);UpdateWindow(window);}
    IMGUI_CHECKVERSION();ImGui::CreateContext();auto& io=ImGui::GetIO();io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;io.IniFilename=nullptr;
    ImGui_ImplWin32_Init(window);ImGui_ImplDX11_Init(device.Get(),device_context.Get());
    int exit_code=0;
    try {
        auto logo = load_logo(instance);
        Application app(window,updates,capture_mode,history_directory,!assistant_context.empty());
        if(!assistant_context.empty())app.load_assistant_context(assistant_context);
        if(!language.empty())app.set_language(language);if(!theme.empty())app.set_theme(theme);
        if(!logo)throw std::runtime_error("Cannot load application logo");
        app.set_logo(static_cast<ImTextureID>(reinterpret_cast<std::uintptr_t>(logo.Get())));
        if(panels_requested)app.set_panels(show_map,show_details);
        if(!scan_path.empty()&&assistant_context.empty())app.scan(scan_path);
        if(!view.empty())app.set_explorer_mode(view=="folder");
        app.set_type_filters(types);app.set_initial_folder(initial_folder);
        if(!percentage_base.empty())app.set_percentage_base(percentage_base=="scan"?2:percentage_base=="folder"?1:0);
        app.set_page(page);
        if(start_desktop_mcp)app.enable_desktop_mcp(desktop_mcp_port);
#ifdef CYDSIZE_UI_PREVIEW
        app.preview_select(preview_selection);
        if(!preview_providers.empty()){std::ifstream stream(preview_providers);app.preview_providers(nlohmann::json::parse(stream));}
        if(preview_detect||!preview_question.empty())app.preview_run_assistant(preview_question);
        if(!preview_input.empty()){std::ifstream stream(preview_input);app.preview_script(nlohmann::json::parse(stream));}
        const auto desktop_stop=history_directory/L"desktop-stop";
        if(preview_desktop){
            app.enable_desktop_mcp();
            const auto connection=app.preview_desktop_connection().dump();
            const auto stream=cymcp::open_private_output_file(history_directory/L"desktop-connection.json");
            if(std::fwrite(connection.data(),1,connection.size(),stream.get())!=connection.size())
                throw std::runtime_error("Cannot write preview connection");
        }
#endif
        bool done=false;int stable_frames=0;const auto began=std::chrono::steady_clock::now();
        while(!done){
            MSG message;while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);if(message.message==WM_QUIT)done=true;}if(done)break;
            if(resize_width&&resize_height){render_target_view.Reset();if(FAILED(swap_chain->ResizeBuffers(0,resize_width,resize_height,DXGI_FORMAT_UNKNOWN,0))||!create_target())throw std::runtime_error("Cannot resize Direct3D surface");resize_width=resize_height=0;}
            if(!capture_mode&&IsIconic(window)){app.pump_desktop();app.poll_updates(false);Sleep(30);continue;}
            ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();
#ifdef CYDSIZE_UI_PREVIEW
            app.preview_input();
#endif
            ImGui::NewFrame();app.draw();ImGui::Render();
            auto* render_target=render_target_view.Get();device_context->OMSetRenderTargets(1,&render_target,nullptr);
            const auto clear=cyui::vec(cyui::palette().bg0);const float color[]={clear.x,clear.y,clear.z,clear.w};device_context->ClearRenderTargetView(render_target_view.Get(),color);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            if(capture_mode){
                bool pending=app.scanning();
#ifdef CYDSIZE_UI_PREVIEW
                pending=pending||(preview_desktop&&!std::filesystem::exists(desktop_stop));
#endif
                stable_frames=pending?0:stable_frames+1;
                if(stable_frames>=30){if(!save_capture(capture_path))exit_code=2;
#ifdef CYDSIZE_UI_PREVIEW
                    std::ofstream diagnostics(history_directory/L"capture-diagnostics.json");diagnostics<<app.preview_diagnostics().dump(2);
#endif
                    done=true;}
                if(std::chrono::duration<double>(std::chrono::steady_clock::now()-began).count()>120){exit_code=3;done=true;}
            }
            const auto present=swap_chain->Present(capture_mode?0:1,0);
            if(present==DXGI_ERROR_DEVICE_REMOVED||present==DXGI_ERROR_DEVICE_RESET)throw std::runtime_error("Direct3D device disconnected");
            if(!capture_mode)app.poll_updates(present==S_OK);
            if(capture_mode||present==DXGI_STATUS_OCCLUDED)Sleep(10);
        }
    }catch(const std::exception& error){
        if(capture_mode)std::fprintf(stderr,"%s\n",error.what());
        else MessageBoxW(window,cydsize::from_utf8(app_locale::message(error.what())).c_str(),L"CyDSize",MB_OK|MB_ICONERROR);
        exit_code=1;
    }
    ImGui_ImplDX11_Shutdown();ImGui_ImplWin32_Shutdown();ImGui::DestroyContext();
    render_target_view.Reset();swap_chain.Reset();device_context.Reset();device.Reset();DestroyWindow(window);UnregisterClassW(wc.lpszClassName,instance);
    if(wc.hIcon)DestroyIcon(wc.hIcon);if(wc.hIconSm)DestroyIcon(wc.hIconSm);
    if(SUCCEEDED(com))CoUninitialize();return exit_code;
}
