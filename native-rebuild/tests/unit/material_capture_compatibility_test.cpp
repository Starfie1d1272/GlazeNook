#include "platform/windows/material/capture_compatibility.h"
#include "platform/windows/material/capture_recovery.h"

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
void Expect(bool value, const char* text) {
    if (!value) { std::cerr << "FAIL: " << text << '\n'; std::exit(1); }
}

struct Session {
    bool setterFails=false, getterFails=false, ignored=false, startFails=false;
    bool borderRequired=true;
    unsigned starts=0;
    std::string calls;
    void IsBorderRequired(bool value) {
        calls+='S';
        if (setterFails) throw std::runtime_error("unsupported or denied");
        if (!ignored) borderRequired=value;
    }
    bool IsBorderRequired() {
        calls+='G';
        if (getterFails) throw std::runtime_error("readback failed");
        return borderRequired;
    }
    void StartCapture() {
        calls+='C';++starts;
        if (startFails) throw std::runtime_error("source unavailable");
    }
};

template<class Action>
void ExpectCompatibilityFailure(Action&& action, HRESULT error, const char* text) {
    bool rejected=false;
    try { action(); }
    catch (const lume_glass::CaptureCompatibilityFailure& failure) {
        rejected=true;Expect(failure.error==error,"original compatibility HRESULT preserved");
    }
    Expect(rejected,text);
}
}

int main() {
    constexpr HRESULT disabledService = HRESULT_FROM_WIN32(ERROR_SERVICE_DISABLED);
    const auto* details = lume_glass::PersistentCaptureFailureDetails(disabledService);
    Expect(details && std::string(details).find("reason=capture-service-disabled") != std::string::npos,
           "diagnostics identify the disabled capture service");
    for (const HRESULT ordinary : {E_FAIL, HRESULT_FROM_WIN32(ERROR_TIMEOUT), E_ACCESSDENIED})
        Expect(!lume_glass::PersistentCaptureFailureDetails(ordinary), "ordinary failures are not permanent service failures");

    // Replay the reported failure: several scenes request the same source
    // every 250 ms for ten minutes, or different sources during an RPC outage.
    const lume_glass::CaptureTarget target{1,2,3,4};
    auto attempts = [&](std::uint32_t error, bool sameWindow) {
        lume_glass::CaptureRecovery<int> recovery;
        unsigned count = 0;
        for (std::uint64_t now = 0; now < 600000; now += 250) {
            for (int scene = 1; scene <= 5; ++scene) {
                const int window = sameWindow ? 1 : scene;
                if (!recovery.CanStart(window, target, now)) continue;
                recovery.Starting(window);
                ++count;
                recovery.Failed(window, target, error, now);
            }
        }
        return count;
    };
    Expect(attempts(0xc000000du, true) == 2, "rejected source stops across shared consumers");
    Expect(attempts(0x80004005u, true) == 8, "generic source backoff remains bounded");
    for (const auto error : {0x80080005u, 0x80010108u, 0x800706bau})
        Expect(attempts(error, false) == 3, "service outage is shared across different sources");
    Expect(attempts(0x80070422u, false) == 1, "disabled service immediately stops new captures");

    lume_glass::CaptureRecovery<int> recovery;
    recovery.Failed(1, target, 0xc000000du, 0);
    recovery.Failed(1, target, 0xc000000du, 1000);
    Expect(!recovery.CanStart(1, target, 60000) && recovery.CanStart(2, target, 60000),
           "rejected source cannot disable healthy windows");
    recovery.Failed(2, target, 0x80080005u, 60000);
    recovery.FrameReady(3);
    Expect(!recovery.CanStart(3, target, 89999) && recovery.CanStart(3, target, 90000),
           "already active source cannot reset global service cooldown");
    recovery.Starting(3);
    recovery.Failed(2, target, 0x80080005u, 90001);
    Expect(!recovery.CanStart(4, target, 90001), "in-flight errors cannot open a second recovery probe");
    recovery.Prune([](int window) { return window != 3; });
    Expect(recovery.CanStart(4, target, 90001), "destroyed probe cannot stall recovery");
    recovery.Starting(4);
    recovery.FrameReady(4);
    Expect(recovery.CanStart(5, target, 90001), "first frame from recovery probe restores service");
    recovery.Reset();
    Expect(recovery.CanStart(1, target, 90002), "display/resume reset permits rejected targets to retry");

    unsigned resources=0;
    volatile bool available=false, queryFailure=true;
    ExpectCompatibilityFailure([&] {
        lume_glass::RequireCaptureBorderControl([&] { return available; }, [] { return E_FAIL; });
        ++resources;
    },HRESULT_FROM_WIN32(ERROR_NOT_SUPPORTED),"missing border API blocks material initialization");
    Expect(resources==0,"unsupported platform creates no material/capture resources");

    ExpectCompatibilityFailure([&] {
        lume_glass::RequireCaptureBorderControl([&] { if (queryFailure) throw std::runtime_error("metadata unavailable"); return true; },
                                               [] { return E_NOINTERFACE; });
        ++resources;
    },E_NOINTERFACE,"failed capability query blocks initialization");
    Expect(resources==0,"failed capability query creates no resources");

    lume_glass::RequireCaptureBorderControl([] { return true; }, [] { return E_FAIL; });
    Session healthy;
    lume_glass::StartMaterialCapture(healthy,[] { return 4; },[] { return E_FAIL; });
    Expect(healthy.starts==1&&healthy.calls=="SGC"&&!healthy.borderRequired,
           "supported session verifies border configuration before starting once");

    for(const HRESULT error : {E_NOINTERFACE,E_ACCESSDENIED}) {
        Session denied;denied.setterFails=true;
        ExpectCompatibilityFailure([&] { lume_glass::StartMaterialCapture(denied,[] { return 4; },[&] { return error; }); },
                                   error,"failed border configuration aborts capture");
        Expect(denied.starts==0&&denied.calls=="S","configuration failure never starts capture");
    }
    Session ignored;ignored.ignored=true;
    ExpectCompatibilityFailure([&] { lume_glass::StartMaterialCapture(ignored,[] { return 4; },[] { return E_FAIL; }); },
                               E_ACCESSDENIED,"system retaining its border rejects decorative capture");
    Expect(ignored.starts==0&&ignored.calls=="SG","ignored configuration never starts capture");

    Session unreadable;unreadable.getterFails=true;
    ExpectCompatibilityFailure([&] { lume_glass::StartMaterialCapture(unreadable,[] { return 4; },[] { return E_UNEXPECTED; }); },
                               E_UNEXPECTED,"failed border readback aborts capture");
    Expect(unreadable.starts==0,"unverified border state never starts capture");

    Session unavailable;unavailable.startFails=true;
    bool ordinaryFailure=false;
    try { lume_glass::StartMaterialCapture(unavailable,[] { return 4; },[] { return E_FAIL; }); }
    catch (const std::runtime_error&) { ordinaryFailure=true; }
    Expect(ordinaryFailure&&unavailable.starts==1,
           "source start failure retains ordinary error handling rather than terminal compatibility state");
    for (const int status : {0, 1, 2, 3, 5, -1}) {
        Session deceptive;deceptive.borderRequired=false;deceptive.ignored=true;
        ExpectCompatibilityFailure([&] {
            lume_glass::StartMaterialCapture(deceptive,[status] { return status; },[] { return E_FAIL; });
        },E_ACCESSDENIED,"only an explicit Allowed permission can start a capture");
        Expect(deceptive.starts==0&&deceptive.calls=="SG",
               "successful setter and false getter cannot bypass denied/prompt/missing permission");
    }
    Session permissionError;
    volatile bool permissionQueryFails=true;
    ExpectCompatibilityFailure([&] {
        lume_glass::StartMaterialCapture(permissionError,[&]() -> int { if (permissionQueryFails) throw std::runtime_error("permission unavailable"); return 4; },
                                       [] { return E_NOINTERFACE; });
    },E_NOINTERFACE,"permission query error fails closed");
    Expect(permissionError.starts==0,"permission query exception never starts a capture");
    unsigned permissionResources=0;
    volatile int startupPermission=3;
    ExpectCompatibilityFailure([&] {
        lume_glass::RequireCapturePermission([&] { return startupPermission; },[] { return E_FAIL; });
        ++permissionResources;
    },E_ACCESSDENIED,"startup prompt-required gate fails before creating graphics resources");
    Expect(permissionResources==0,"ungranted permission creates no capture resources");
    int livePermission=4;
    lume_glass::RequireCapturePermission([&] { return livePermission; },[] { return E_FAIL; });
    livePermission=2;
    ExpectCompatibilityFailure([&] {
        lume_glass::RequireCapturePermission([&] { return livePermission; },[] { return E_FAIL; });
    },E_ACCESSDENIED,"permission recheck detects a grant revoked after initialization");
    Expect(lume_glass::CapturePermissionRequestable(3,ERROR_INSUFFICIENT_BUFFER),"a packaged process awaiting its prompt may ask");
    Expect(!lume_glass::CapturePermissionRequestable(3,APPMODEL_ERROR_NO_PACKAGE),"an unpackaged process never asks");
    for(const int status:{-1,0,1,2,4})
        Expect(!lume_glass::CapturePermissionRequestable(status,ERROR_INSUFFICIENT_BUFFER),"denied, undeclared and granted states never ask");
    std::cout << "PASS material capture capability, permission and start ordering\n";
}
