#pragma once
// WebView2 host for the React UI. Standalone: all calls and callbacks run on the STA thread that owns the window.
#include <windows.h>
#include <shlwapi.h>
#include <functional>
#include <memory>
#include <string>
#include "WebView2.h"

namespace snuw {

class WebViewHost {
public:
    static constexpr const wchar_t* ORIGIN = L"https://app.snuw/";
    // Returns false when the path is not a bundled UI file.
    using Assets = std::function<bool(const std::wstring& path, std::string& bytes, std::wstring& mime)>;
    using Message = std::function<void(const std::wstring& json)>;
    using Failure = std::function<void(HRESULT code)>;
    // Answers one request later, from the window's thread. An empty body is a 404.
    using Reply = std::function<void(const std::string& bytes, const std::wstring& mime)>;
    // Returns true after calling take() to answer the request later.
    using Deferred = std::function<bool(const std::wstring& path, const std::function<Reply()>& take)>;

    ~WebViewHost() { close(); }

    void create(HWND window, const std::wstring& loaderDll, const std::wstring& userData, Assets assets, Message message, Failure failure, Deferred deferred = {}) {
        close();
        state = std::make_shared<State>();
        auto s = state;
        s->window = window; s->assets = std::move(assets); s->message = std::move(message); s->failure = std::move(failure); s->deferred = std::move(deferred);
        HMODULE loader = LoadLibraryExW(loaderDll.c_str(), nullptr, LOAD_WITH_ALTERED_SEARCH_PATH);
        if (!loader) { s->fail(HRESULT_FROM_WIN32(GetLastError())); return; }
        using Create = HRESULT(STDAPICALLTYPE*)(PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions*, ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*);
        auto make = reinterpret_cast<Create>(reinterpret_cast<void*>(GetProcAddress(loader, "CreateCoreWebView2EnvironmentWithOptions")));
        if (!make) { s->fail(E_NOINTERFACE); return; }
        static const IID id{0x4e8a3389,0xc9d8,0x4bd2,{0xb6,0xb5,0x12,0x4f,0xee,0x6c,0xc1,0x4d}};
        auto done = new Handler<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler, HRESULT, ICoreWebView2Environment*>(id,
            [s](HRESULT code, ICoreWebView2Environment* environment) {
                if (!s->alive) return S_OK;
                if (FAILED(code) || !environment) { s->fail(code); return S_OK; }
                environment->AddRef(); s->environment = environment;
                createController(s);
                return S_OK;
            });
        HRESULT code = make(nullptr, userData.c_str(), nullptr, done);
        done->Release();
        if (FAILED(code)) s->fail(code);
    }

    void setBounds(const RECT& area) {
        if (!state) return;
        if (EqualRect(&state->bounds, &area)) return;
        state->bounds = area;
        if (state->controller) state->controller->put_Bounds(area);
    }

    void setVisible(bool visible) {
        if (!state) return;
        state->visible = visible;
        if (state->controller) state->controller->put_IsVisible(visible);
    }

    void moved() { if (state && state->controller) state->controller->NotifyParentWindowPositionChanged(); }

    void post(const std::wstring& json) {
        if (state && state->view) state->view->PostWebMessageAsJson(json.c_str());
    }

    // Test support: run a script in the page, or save the rendered page as PNG.
    void execute(const std::wstring& script, std::function<void(const std::wstring&)> done) {
        if (!state || !state->view) return;
        static const IID id{0x49511172,0xcc67,0x4bca,{0x99,0x23,0x13,0x71,0x12,0xf4,0xc4,0xcc}};
        auto handler = new Handler<ICoreWebView2ExecuteScriptCompletedHandler, HRESULT, LPCWSTR>(id,
            [done](HRESULT, LPCWSTR result) { done(result ? result : L""); return S_OK; });
        state->view->ExecuteScript(script.c_str(), handler);
        handler->Release();
    }

    void capture(const std::wstring& file, std::function<void(HRESULT)> done) {
        if (!state || !state->view) return;
        IStream* stream = nullptr;
        if (FAILED(SHCreateStreamOnFileEx(file.c_str(), STGM_WRITE | STGM_CREATE, FILE_ATTRIBUTE_NORMAL, TRUE, nullptr, &stream))) { done(E_FAIL); return; }
        static const IID id{0x697e05e9,0x3d8f,0x45fa,{0x96,0xf4,0x8f,0xfe,0x1e,0xde,0xda,0xf5}};
        auto handler = new Handler<ICoreWebView2CapturePreviewCompletedHandler, HRESULT>(id,
            [done, stream](HRESULT code) { stream->Release(); done(code); return S_OK; });
        state->view->CapturePreview(COREWEBVIEW2_CAPTURE_PREVIEW_IMAGE_FORMAT_PNG, stream, handler);
        handler->Release();
    }

    void close() {
        if (!state) return;
        state->alive = false;
        if (state->controller) state->controller->Close();
        release(state->view); release(state->controller); release(state->environment);
        state.reset();
    }

private:
    struct State {
        bool alive = true;
        HWND window = nullptr;
        RECT bounds{};
        bool visible = false;
        Assets assets; Message message; Failure failure; Deferred deferred;
        ICoreWebView2Environment* environment = nullptr;
        ICoreWebView2Controller* controller = nullptr;
        ICoreWebView2* view = nullptr;
        void fail(HRESULT code) { if (alive && failure) failure(code); }
    };
    std::shared_ptr<State> state;

    template<class T> static void release(T*& value) { if (value) { value->Release(); value = nullptr; } }

    template<class I, class... A> struct Handler final : I {
        IID id; std::function<HRESULT(A...)> run; LONG refs = 1;
        Handler(const IID& iid, std::function<HRESULT(A...)> callback) : id(iid), run(std::move(callback)) {}
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** out) override {
            if (!out) return E_POINTER;
            if (IsEqualGUID(riid, id) || IsEqualGUID(riid, IID{0,0,0,{0xc0,0,0,0,0,0,0,0x46}})) { *out = static_cast<I*>(this); AddRef(); return S_OK; }
            *out = nullptr; return E_NOINTERFACE;
        }
        ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs); }
        ULONG STDMETHODCALLTYPE Release() override { LONG left = InterlockedDecrement(&refs); if (!left) delete this; return left; }
        HRESULT STDMETHODCALLTYPE Invoke(A... args) override { return run(args...); }
    };

    static std::wstring take(LPWSTR value) { std::wstring result = value ? value : L""; CoTaskMemFree(value); return result; }
    static bool local(const std::wstring& uri) { return uri.rfind(ORIGIN, 0) == 0; }

    static void respond(const State& s, ICoreWebView2WebResourceRequestedEventArgs* args, bool found, const std::string& bytes, const std::wstring& mime) {
        IStream* stream = found ? SHCreateMemStream(reinterpret_cast<const BYTE*>(bytes.data()), static_cast<UINT>(bytes.size())) : nullptr;
        std::wstring headers = found ? L"Content-Type: " + mime + L"\r\nCache-Control: no-store" : L"";
        ICoreWebView2WebResourceResponse* response = nullptr;
        s.environment->CreateWebResourceResponse(stream, found ? 200 : 404, found ? L"OK" : L"Not Found", headers.c_str(), &response);
        if (response) { args->put_Response(response); response->Release(); }
        if (stream) stream->Release();
    }

    static Reply later(const std::shared_ptr<State>& s, ICoreWebView2WebResourceRequestedEventArgs* args) {
        struct Pending {
            ICoreWebView2WebResourceRequestedEventArgs* args = nullptr; ICoreWebView2Deferral* deferral = nullptr;
            ~Pending() { if (deferral) deferral->Release(); if (args) args->Release(); }
        };
        auto pending = std::make_shared<Pending>();
        args->AddRef(); pending->args = args; args->GetDeferral(&pending->deferral);
        std::weak_ptr<State> weak = s;
        return [weak, pending](const std::string& bytes, const std::wstring& mime) {
            auto s = weak.lock(); if (!s || !s->alive || !pending->deferral) return;
            respond(*s, pending->args, !bytes.empty(), bytes, mime);
            pending->deferral->Complete();
        };
    }

    static void createController(const std::shared_ptr<State>& s) {
        static const IID id{0x6c4819f3,0xc9b7,0x4260,{0x81,0x27,0xc9,0xf5,0xbd,0xe7,0xf6,0x8c}};
        auto done = new Handler<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler, HRESULT, ICoreWebView2Controller*>(id,
            [s](HRESULT code, ICoreWebView2Controller* controller) {
                if (!s->alive) { if (controller) controller->Close(); return S_OK; }
                if (FAILED(code) || !controller) { s->fail(code); return S_OK; }
                controller->AddRef(); s->controller = controller;
                controller->get_CoreWebView2(&s->view);
                if (!s->view) { s->fail(E_FAIL); return S_OK; }
                attach(s);
                if (IsRectEmpty(&s->bounds)) GetClientRect(s->window, &s->bounds);
                controller->put_Bounds(s->bounds); controller->put_IsVisible(s->visible);
                // Dark background before the first paint (#111111).
                static const IID colorId{0xc979903e,0xd4ca,0x4228,{0x92,0xeb,0x47,0xee,0x3f,0xa9,0x6e,0xab}};
                ICoreWebView2Controller2* colored = nullptr;
                if (SUCCEEDED(controller->QueryInterface(colorId, reinterpret_cast<void**>(&colored))) && colored) { colored->put_DefaultBackgroundColor({255, 17, 17, 17}); colored->Release(); }
                s->view->Navigate((std::wstring(ORIGIN) + L"index.html").c_str());
                return S_OK;
            });
        s->environment->CreateCoreWebView2Controller(s->window, done);
        done->Release();
    }

    static void attach(const std::shared_ptr<State>& s) {
        ICoreWebView2Settings* settings = nullptr;
        if (SUCCEEDED(s->view->get_Settings(&settings)) && settings) {
            settings->put_AreDevToolsEnabled(FALSE); settings->put_AreDefaultContextMenusEnabled(FALSE);
            settings->put_IsStatusBarEnabled(FALSE); settings->put_IsZoomControlEnabled(FALSE);
            settings->Release();
        }
        // Handlers are owned by the view, so they keep only a weak reference to avoid a cycle through State.
        std::weak_ptr<State> weak = s;
        EventRegistrationToken token{};

        static const IID navigationId{0x9adbe429,0xf36d,0x432b,{0x9d,0xdc,0xf8,0x88,0x1f,0xbd,0x76,0xe3}};
        auto navigation = new Handler<ICoreWebView2NavigationStartingEventHandler, ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs*>(navigationId,
            [](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs* args) {
                LPWSTR uri = nullptr; args->get_Uri(&uri);
                if (!local(take(uri))) args->put_Cancel(TRUE);
                return S_OK;
            });
        s->view->add_NavigationStarting(navigation, &token); navigation->Release();

        static const IID windowId{0xd4c185fe,0xc81c,0x4989,{0x97,0xaf,0x2d,0x3f,0xa7,0xab,0x56,0x51}};
        auto popup = new Handler<ICoreWebView2NewWindowRequestedEventHandler, ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs*>(windowId,
            [](ICoreWebView2*, ICoreWebView2NewWindowRequestedEventArgs* args) { args->put_Handled(TRUE); return S_OK; });
        s->view->add_NewWindowRequested(popup, &token); popup->Release();

        static const IID messageId{0x57213f19,0x00e6,0x49fa,{0x8e,0x07,0x89,0x8e,0xa0,0x1e,0xcb,0xd2}};
        auto received = new Handler<ICoreWebView2WebMessageReceivedEventHandler, ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs*>(messageId,
            [weak](ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) {
                auto s = weak.lock(); if (!s || !s->alive || !s->message) return S_OK;
                LPWSTR source = nullptr; args->get_Source(&source);
                if (!local(take(source))) return S_OK;
                LPWSTR json = nullptr;
                if (SUCCEEDED(args->get_WebMessageAsJson(&json))) s->message(take(json));
                return S_OK;
            });
        s->view->add_WebMessageReceived(received, &token); received->Release();

        static const IID resourceId{0xab00b74c,0x15f1,0x4646,{0x80,0xe8,0xe7,0x63,0x41,0xd2,0x5d,0x71}};
        auto resource = new Handler<ICoreWebView2WebResourceRequestedEventHandler, ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs*>(resourceId,
            [weak](ICoreWebView2*, ICoreWebView2WebResourceRequestedEventArgs* args) {
                auto s = weak.lock(); if (!s || !s->alive) return S_OK;
                ICoreWebView2WebResourceRequest* request = nullptr; args->get_Request(&request); if (!request) return S_OK;
                LPWSTR raw = nullptr; request->get_Uri(&raw); request->Release();
                std::wstring uri = take(raw); if (!local(uri)) return S_OK;
                std::wstring path = uri.substr(wcslen(ORIGIN)); path = path.substr(0, path.find_first_of(L"?#"));
                if (s->deferred && s->deferred(path, [&] { return later(s, args); })) return S_OK;
                std::string bytes; std::wstring mime;
                bool found = s->assets && s->assets(path, bytes, mime);
                respond(*s, args, found, bytes, mime);
                return S_OK;
            });
        s->view->AddWebResourceRequestedFilter((std::wstring(ORIGIN) + L"*").c_str(), COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
        s->view->add_WebResourceRequested(resource, &token); resource->Release();
    }
};

}
