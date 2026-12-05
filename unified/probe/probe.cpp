#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.UI.Core.h>
#include <atomic>
#include <chrono>
#include <thread>
#include <filesystem>
#include <fstream>

extern "C" __declspec(dllimport) int PackageMarker();
using namespace winrt;
using namespace Windows::ApplicationModel;
using namespace Windows::ApplicationModel::Core;
using namespace Windows::UI::Core;

void roomProof(int,const std::filesystem::path&);

struct View : implements<View, IFrameworkView> {
    std::atomic<bool> complete{false};
    std::thread worker;
    CoreWindow window{nullptr};

    void Initialize(CoreApplicationView const& view) {
        view.Activated([this](auto const&, Activation::IActivatedEventArgs const& args) {
            wchar_t path[32768]{};
            GetModuleFileNameW(GetModuleHandleW(L"slotprobe.dll"), path, ARRAYSIZE(path));
            auto local = std::filesystem::path(Windows::Storage::ApplicationData::Current().LocalFolder().Path().c_str());
            if (worker.joinable()) return;
            std::string protocolUri;
            if (auto protocol = args.try_as<Activation::ProtocolActivatedEventArgs>())
                protocolUri = to_string(protocol.Uri().RawUri());
            if (window) window.Activate();
            const auto module = to_string(path);
            std::ofstream(local / "native-started.txt") << PROBE_ID << " " << protocolUri;
            // SDL games poll their transport on the game thread. Return from activation
            // promptly and keep the actual CoreWindow dispatcher serviceable on its UI thread.
            worker = std::thread([this, local, module, protocolUri] {
                try {
                    init_apartment(apartment_type::multi_threaded);
                    roomProof(PROBE_ID, local);
                } catch (const hresult_error& error) {
                    std::ofstream(local / "room-failure.txt") << "WinRT " << std::hex
                        << error.code().value << " " << to_string(error.message());
                } catch (const std::exception& error) {
                    std::ofstream(local / "room-failure.txt") << error.what();
                } catch (...) {
                    std::ofstream(local / "room-failure.txt") << "Unrecognized native exception";
                }
                std::ofstream result(local / (std::to_string(PROBE_ID) + ".txt"));
                result << PackageMarker() << "\n" << module << "\n" << protocolUri << "\n";
                result.close();
                complete = true;
            });
        });
    }
    void SetWindow(CoreWindow const& value) { window = value; }
    void Load(hstring const&) {}
    void Run() {
        while (!complete) {
            window.Dispatcher().ProcessEvents(CoreProcessEventsOption::ProcessAllIfPresent);
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        if (worker.joinable()) worker.join();
    }
    void Uninitialize() {}
};
struct Source : implements<Source, IFrameworkViewSource> {
    IFrameworkView CreateView() const { return make<View>(); }
};
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    init_apartment(apartment_type::multi_threaded);
    CoreApplication::Run(make<Source>());
    return 0;
}
