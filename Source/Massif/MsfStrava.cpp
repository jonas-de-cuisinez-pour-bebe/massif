#include "MsfStrava.h"
#include "HAL/PlatformProcess.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#if PLATFORM_MAC
#include "Mac/MacSystemIncludes.h"
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#pragma clang diagnostic ignored "-Wshadow"
#include "MsfEnvoi.h"
#pragma clang diagnostic pop

static envoi::Facteur* Man = nullptr; // vit aussi longtemps que le jeu
static std::string Raw(const FString& S) { return std::string(TCHAR_TO_UTF8(*S)); }
static FString Own(const std::string& S) { return FString(UTF8_TO_TCHAR(S.c_str())); }

void MsfStrava::Start(bool bFake)
{
	if (Man) { Man->relit(false); return; } // une nouvelle seance : l'envoi de la precedente est oublie
	FString Base = TEXT("https://www.strava.com");
	FParse::Value(FCommandLine::Get(), TEXT("strava="), Base);
	if (!Base.StartsWith(TEXT("http://127.0.0.1:"))) Base = TEXT("https://www.strava.com");
	Man = new envoi::Facteur;
	Man->ouvre(Raw(Base), bFake);
}

MsfStrava::FState MsfStrava::Read()
{
	FState S;
	if (!Man) return S;
	const envoi::Etat E = Man->etat();
	S.Step = EStep(uint8(E.etape)); S.Id = Own(E.numero); S.Why = Own(E.pourquoi); S.Url = Own(E.adresse); S.bSecret = E.secret; S.bAlready = E.deja;
	return S;
}
static_assert(uint8(MsfStrava::EStep::Failed) == uint8(envoi::Etape::Echec) && uint8(MsfStrava::EStep::Ready) == uint8(envoi::Etape::Pret));

void MsfStrava::Unlock() { if (Man) Man->relit(true); }
bool MsfStrava::Take(const FString& Text) { return Man && Man->prend(Raw(Text)); }
void MsfStrava::Join() { if (Man) Man->relie(); }
void MsfStrava::Cancel() { if (Man) Man->annule(); }
void MsfStrava::Send(const FString& File, const FString& Title, const FString& Text, const FString& Mark) { if (Man) Man->publie({ Raw(File), Raw(Title), Raw(Text), Raw(Mark) }); }
void MsfStrava::Forget() { if (Man) Man->efface(); }
void MsfStrava::Show(const TArray<FString>& Files)
{
	NSMutableArray* L = [NSMutableArray array]; // garde par le bloc jusqu'a la fin
	for (const FString& F : Files) if (NSString* P = [NSString stringWithUTF8String:TCHAR_TO_UTF8(*F)]) [L addObject:[NSURL fileURLWithPath:P]];
	dispatch_after(dispatch_time(DISPATCH_TIME_NOW, int64(1.5 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{ [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:L]; });
}
#else
void MsfStrava::Start(bool) {}
MsfStrava::FState MsfStrava::Read() { return FState(); }
void MsfStrava::Unlock() {}
bool MsfStrava::Take(const FString&) { return false; }
void MsfStrava::Join() {}
void MsfStrava::Cancel() {}
void MsfStrava::Send(const FString&, const FString&, const FString&, const FString&) {}
void MsfStrava::Forget() {}
void MsfStrava::Show(const TArray<FString>&) {}
#endif

void MsfStrava::Browse(const FString& Url) { FPlatformProcess::LaunchURL(*Url, nullptr, nullptr); }
