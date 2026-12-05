#include <windows.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.ApplicationModel.Activation.h>
#include <winrt/Windows.ApplicationModel.Core.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.UI.Core.h>
#include <filesystem>
#include <fstream>

extern "C" __declspec(dllimport) int PackageMarker();
using namespace winrt;
using namespace Windows::ApplicationModel;
using namespace Windows::ApplicationModel::Core;
using namespace Windows::UI::Core;

void roomProof(int,const std::filesystem::path&);

struct View : implements<View, IFrameworkView> {
    bool complete = false;
    CoreWindow window{nullptr};

    void Initialize(CoreApplicationView const& view) {
        view.Activated([this](auto const&, Activation::IActivatedEventArgs const& args) {
            wchar_t path[32768]{};
            GetModuleFileNameW(GetModuleHandleW(L"slotprobe.dll"), path, ARRAYSIZE(path));
            auto local = std::filesystem::path(Windows::Storage::ApplicationData::Current().LocalFolder().Path().c_str());
            try { roomProof(PROBE_ID, local); }
            catch (const std::exception& error) {
                std::ofstream(local / "room-failure.txt") << error.what();
            }
            std::ofstream result(local / (std::to_string(PROBE_ID) + ".txt"));
            result << PackageMarker() << "\n" << to_string(path) << "\n";
            if (auto protocol = args.try_as<Activation::ProtocolActivatedEventArgs>()) {
                result << to_string(protocol.Uri().RawUri()) << "\n";
            }
            result.close();
            if (window) window.Activate();
            complete = true;
        });
    }
    void SetWindow(CoreWindow const& value) { window = value; }
    void Load(hstring const&) {}
    void Run() {
        while (!complete) window.Dispatcher().ProcessEvents(CoreProcessEventsOption::ProcessOneAndAllPending);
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
