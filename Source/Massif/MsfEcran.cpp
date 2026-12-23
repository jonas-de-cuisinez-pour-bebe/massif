#include "MsfEcran.h"
#if PLATFORM_MAC
#include "Mac/MacSystemIncludes.h"
#include <atomic>
#import <QuartzCore/CAMetalLayer.h>
#import <Metal/Metal.h>
#import <objc/runtime.h>
#import <IOKit/ps/IOPSKeys.h>
#import <IOKit/ps/IOPowerSources.h>
#import <IOKit/pwr_mgt/IOPMLib.h>

namespace
{
	// Tableau fixe, sans verrou ni destructeur : macOS peut encore dater une image pendant que le jeu se ferme.
	constexpr int32 Room = 16384;
	double Shown[Room];
	std::atomic<int32> Count{ 0 }, Unseen{ 0 };
	std::atomic<bool> bFront{ false }, bVisible{ true };
	IMP Before = nullptr;

	id Next(id Self, SEL Cmd)
	{
		id D = ((id (*)(id, SEL))Before)(Self, Cmd);
		if (D)
		{
			[(id<MTLDrawable>)D addPresentedHandler:^(id<MTLDrawable> X)
			{
				const double T = X.presentedTime;
				if (T <= 0) { ++Unseen; return; }
				const int32 K = Count++;
				if (K < Room) Shown[K] = T;
			}];
		}
		return D;
	}
}

double MsfEcran::Hz() { const double F = [NSScreen mainScreen].maximumFramesPerSecond; return F >= 30 ? F : 60; }

static void Look()
{
	dispatch_async(dispatch_get_main_queue(), ^{
		bool bSeen = false;
		for (NSWindow* W in NSApp.windows) bSeen |= W.visible && W.onActiveSpace && (W.occlusionState & NSWindowOcclusionStateVisible) != 0;
		bVisible = bSeen; bFront = bSeen && NSApp.active;
	});
}
bool MsfEcran::Front() { Look(); return bFront; }
bool MsfEcran::Seen() { Look(); return bVisible; }

void MsfEcran::Wake()
{
	static IOPMAssertionID Id = 0;
	IOPMAssertionDeclareUserActivity(CFSTR("Massif"), kIOPMUserActiveLocal, &Id);
}

void MsfEcran::Start()
{
	if (Before) return;
	Method M = class_getInstanceMethod(NSClassFromString(@"CAMetalLayer"), @selector(nextDrawable));
	if (M) Before = method_setImplementation(M, (IMP)Next);
}

void MsfEcran::Reset() { Count = 0; Unseen = 0; }

FString MsfEcran::Report()
{
	const int32 Num = FMath::Min(Count.load(), Room);
	if (Num < 2) return TEXT("fenetre cachee");
	TArray<double> T(Shown, Num);
	T.Sort();
	const double F = Hz();
	int32 Missed = 0;
	double Worst = 0;
	for (int32 K = 1; K < Num; ++K) { const double G = T[K] - T[K - 1]; Missed += FMath::Max(0, FMath::RoundToInt32(G * F) - 1); Worst = FMath::Max(Worst, G); }
	return FString::Printf(TEXT("ecran %.0f Hz : %d images en %.1f s, %d rafraichissements manques, pire %.0f ms"), F, Num, T.Last() - T[0], Missed, Worst * 1000);
}

double MsfEcran::Battery()
{
	double R = -1;
	CFTypeRef Info = IOPSCopyPowerSourcesInfo();
	if (!Info) return R;
	CFArrayRef List = IOPSCopyPowerSourcesList(Info);
	for (CFIndex K = 0; List && K < CFArrayGetCount(List); ++K)
	{
		NSDictionary* D = (NSDictionary*)IOPSGetPowerSourceDescription(Info, CFArrayGetValueAtIndex(List, K));
		if (![D[@(kIOPSTypeKey)] isEqual:@(kIOPSInternalBatteryType)] || ![D[@(kIOPSPowerSourceStateKey)] isEqual:@(kIOPSBatteryPowerValue)]) continue;
		R = [D[@(kIOPSCurrentCapacityKey)] doubleValue] / FMath::Max(1.0, [D[@(kIOPSMaxCapacityKey)] doubleValue]);
	}
	if (List) CFRelease(List);
	CFRelease(Info);
	return R;
}
#else
double MsfEcran::Battery() { return -1; }
bool MsfEcran::Seen() { return true; }
void MsfEcran::Wake() {}
double MsfEcran::Hz() { return 60; }
bool MsfEcran::Front() { return true; }
void MsfEcran::Start() {}
void MsfEcran::Reset() {}
FString MsfEcran::Report() { return FString(); }
#endif
