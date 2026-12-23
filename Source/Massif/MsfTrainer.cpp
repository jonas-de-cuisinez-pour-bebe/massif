#include "MsfTrainer.h"
#include "MsfFtms.h"
#include "MsfGearbox.h"
#include "HAL/PlatformProcess.h"
#include "HAL/PlatformTime.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeLock.h"

namespace
{
	FCriticalSection Door; // les messages arrivent sur un autre fil que le jeu
	MsfTrainer::FSense Now;
	double Last = 0, Turned = 0;
	boite::Frein Wish;

	void Turn(MsfTrainer::EState E) { FScopeLock L(&Door); if (Now.State != E) { Now.State = E; Turned = FPlatformTime::Seconds(); } }
	void Take(const ftms::Mesure& M)
	{
		if (M.watts < 0 && M.kmh < 0 && M.cadence < 0) return;
		FScopeLock L(&Door);
		if (M.watts >= 0) Now.Watts = M.watts;
		if (M.kmh >= 0) Now.Kmh = M.kmh;
		if (M.cadence >= 0) Now.Cadence = M.cadence;
		Last = FPlatformTime::Seconds();
		++Now.Heard;
	}

	/** Cycliste imaginaire sur un D100 : il tient sa puissance, le frein obeit avec le meme retard, et ses messages passent par le vrai decodeur. */
	struct
	{
		double Watts = 0, V = 0, At = 0, Begun = 0, Told = 0, Pull = 5;
		TArray<double> Rests; // « -pauses=30:55:90:120 » : il s'arrete a 30 s, repart a 55 s...
		void Step()
		{
			const double T = FPlatformTime::Seconds();
			if (At == 0) At = Begun = T;
			for (; At < T; At += 0.01)
			{
				const double Rpm = V / 5.0 * 60, W = Rpm * UE_DOUBLE_PI / 30;
				int32 Half = 0; for (double R : Rests) Half += At - Begun > R;
				const double Torque = At - Begun < 9 || Half % 2 ? 0 : Rpm < 40 ? 32 : FMath::Min(Watts / W, 62.0) * FMath::Clamp((125 - Rpm) / 18, 0.0, 1.0); // il monte en selle au bout de neuf secondes
				static const boite::Loi D100;
				Pull += (D100.force(Wish, V) - Pull) * 0.01 / 1.0;
				V = FMath::Max(0.0, V + (Torque * UE_DOUBLE_TWO_PI / 5.0 - Pull) / 15.5 * 0.01);
				if (At - Told < 0.27) continue;
				Told = At;
				const uint16 K = uint16(V * 360), P = uint16(Pull * V);
				const uint8 D[6] = { 0x40, 0, uint8(K & 255), uint8(K >> 8), uint8(P & 255), uint8(P >> 8) };
				Take(ftms::velo(D, 6));
			}
		}
	} Ghost;

	void Pretend(double Watts)
	{
		Ghost.Watts = Watts;
		FString List; TArray<FString> P;
		if (FParse::Value(FCommandLine::Get(), TEXT("pauses="), List)) { List.ParseIntoArray(P, TEXT(":")); for (const FString& X : P) Ghost.Rests.Add(FCString::Atod(*X)); }
		Now.Name = TEXT("home trainer d'essai"); Now.Id = TEXT("essai"); Now.bBrake = true; Now.Steepest = 0.06;
		Turn(MsfTrainer::EState::Ready);
	}
}

MsfTrainer::FSense MsfTrainer::Read()
{
	if (Ghost.Watts > 0) Ghost.Step();
	FScopeLock L(&Door);
	FSense R = Now;
	const double T = FPlatformTime::Seconds();
	R.Age = Last > 0 ? T - Last : 1e9;
	R.Since = T - Turned;
	return R;
}

void MsfTrainer::Feel(double Grade, double Rolling, double Air)
{
	FScopeLock L(&Door);
	Wish = { Grade, Rolling, Air };
}

#if PLATFORM_MAC
#include "Mac/MacSystemIncludes.h"
#import <CoreBluetooth/CoreBluetooth.h>

static CBUUID* Uid(uint16 N) { return [CBUUID UUIDWithString:[NSString stringWithFormat:@"%04X", N]]; }
static bool Is(CBAttribute* A, uint16 N) { return [A.UUID isEqual:Uid(N)]; }
static bool Starts(CBAttribute* A, NSString* S) { return [A.UUID.UUIDString hasPrefix:S]; }

/** L'oreille du jeu : cherche, relie, ecoute, et transmet la pente. Tout se passe sur son propre fil ; elle vit aussi longtemps que le jeu. */
@interface MsfOreille : NSObject <CBCentralManagerDelegate, CBPeripheralDelegate>
{
@public
	CBCentralManager* Hub;
	CBPeripheral *Bike, *Best;
	CBCharacteristic* Brake;
	NSMutableArray<CBPeripheral*>* Pods;
	NSString* Known;
	dispatch_queue_t Line;
	dispatch_source_t Beat;
	ftms::Manivelle Crank;
	bool bMine, bBikePower;
	int BestMark;
	double AskedAt, SentAt;
	uint8_t Sent[7];
	unsigned Down[4];
	int Held[4];
}
- (void)beat;
- (void)leave;
@end

@implementation MsfOreille
- (void)centralManagerDidUpdateState:(CBCentralManager*)C
{
	if (C.state == CBManagerStatePoweredOn)
	{
		Turn(MsfTrainer::EState::Search);
		BestMark = -100000;
		// Certains home trainers n'annoncent pas leurs services : on ecoute tout le monde et on trie nous-memes.
		[C scanForPeripheralsWithServices:nil options:nil];
	}
	else if (C.state == CBManagerStateUnauthorized) Turn(MsfTrainer::EState::Denied);
	else Turn(MsfTrainer::EState::Off);
}

- (void)centralManager:(CBCentralManager*)C didDiscoverPeripheral:(CBPeripheral*)P advertisementData:(NSDictionary*)A RSSI:(NSNumber*)Signal
{
	NSArray* S = A[CBAdvertisementDataServiceUUIDsKey];
	NSString* Name = [(A[CBAdvertisementDataLocalNameKey] ?: P.name ?: @"") lowercaseString];
	if ([Name containsString:@"zwift click"])
	{
		// Un boitier s'annonce quand on appuie dessus. Il se rendort ensuite ; la demande de liaison reste ouverte.
		if (Pods.count < 4 && ![Pods containsObject:P]) { [Pods addObject:P]; P.delegate = self; [C connectPeripheral:P options:nil]; }
		return;
	}
	if (Bike) return;
	const bool bTrainer = [S containsObject:Uid(0x1826)], bPower = [S containsObject:Uid(0x1818)];
	bool bNamed = false;
	for (NSString* W in @[@"rysel", @"kickr", @"tacx", @"direto", @"suito", @"zumo", @"justo", @"zwift hub", @"victory", @"volt", @"magene", @"thinkrider", @"saris", @"hammer", @"zycle", @"bkool"]) bNamed |= [Name containsString:W];
	if (!bTrainer && !bPower && !bNamed) return;
	const bool bFriend = Known && [P.identifier.UUIDString isEqualToString:Known];
	const int Mark = (bFriend ? 10000 : 0) + (bTrainer || bNamed ? 1000 : 0) + Signal.intValue;
	if (Mark <= BestMark) return;
	const bool bFirst = BestMark == -100000;
	BestMark = Mark;
	[P retain]; [Best release]; Best = P;
	if (bFriend) [self join];
	else if (bFirst) dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 2500 * NSEC_PER_MSEC), Line, ^{ [self join]; }); // le temps de comparer s'il y en a plusieurs
}

- (void)join
{
	if (Bike || !Best) return;
	Bike = [Best retain];
	Bike.delegate = self;
	{ FScopeLock L(&Door); Now.Name = FString(Bike.name ?: @"home trainer"); Now.Id = FString(Bike.identifier.UUIDString); }
	Turn(MsfTrainer::EState::Join);
	[Hub connectPeripheral:Bike options:nil];
}

- (void)centralManager:(CBCentralManager*)C didConnectPeripheral:(CBPeripheral*)P
{
	if (P == Bike) [P discoverServices:@[Uid(0x1826), Uid(0x1818)]];
	else { FScopeLock L(&Door); ++Now.Pods; [P discoverServices:nil]; }
}
- (void)centralManager:(CBCentralManager*)C didFailToConnectPeripheral:(CBPeripheral*)P error:(NSError*)E { [C connectPeripheral:P options:nil]; }
- (void)centralManager:(CBCentralManager*)C didDisconnectPeripheral:(CBPeripheral*)P error:(NSError*)E
{
	if (P == Bike)
	{
		bMine = false; Brake = nil; SentAt = 0;
		{ FScopeLock L(&Door); ++Now.Drops; Now.bBrake = false; Now.Watts = 0; }
		Turn(MsfTrainer::EState::Lost);
	}
	else { FScopeLock L(&Door); Now.Pods = FMath::Max(0, Now.Pods - 1); }
	[C connectPeripheral:P options:nil]; // sans limite de temps : macOS le relie des qu'il revient
}

- (void)peripheral:(CBPeripheral*)P didDiscoverServices:(NSError*)E { for (CBService* S in P.services) [P discoverCharacteristics:nil forService:S]; }
- (void)peripheral:(CBPeripheral*)P didDiscoverCharacteristicsForService:(CBService*)S error:(NSError*)E
{
	for (CBCharacteristic* Q in S.characteristics)
	{
		if (P != Bike) { if (Starts(Q, @"00000002-19CA") || Starts(Q, @"00000004-19CA")) [P setNotifyValue:YES forCharacteristic:Q]; continue; }
		if (Is(Q, 0x2AD2) || Is(Q, 0x2A63) || Is(Q, 0x2AD9)) [P setNotifyValue:YES forCharacteristic:Q];
		if (Is(Q, 0x2AD5)) [P readValueForCharacteristic:Q];
		if (Is(Q, 0x2AD9)) { Brake = Q; AskedAt = FPlatformTime::Seconds(); } // la demande part des que ses reponses sont ecoutees
	}
}

- (void)peripheral:(CBPeripheral*)P didUpdateNotificationStateForCharacteristic:(CBCharacteristic*)Q error:(NSError*)E
{
	if (P == Bike) { if (Is(Q, 0x2AD9)) [self ask]; return; }
	if (!Starts(Q, @"00000004-19CA")) return;
	for (CBCharacteristic* H in Q.service.characteristics) // le boitier attend un bonjour avant de parler
		if (Starts(H, @"00000003-19CA")) [P writeValue:[@"RideOn" dataUsingEncoding:NSASCIIStringEncoding] forCharacteristic:H type:CBCharacteristicWriteWithoutResponse];
}

- (void)ask
{
	if (!Brake) return;
	const uint8_t Hello = 0; // « je prends les commandes »
	AskedAt = FPlatformTime::Seconds();
	[Bike writeValue:[NSData dataWithBytes:&Hello length:1] forCharacteristic:Brake type:CBCharacteristicWriteWithResponse];
}

- (void)peripheral:(CBPeripheral*)P didUpdateValueForCharacteristic:(CBCharacteristic*)Q error:(NSError*)E
{
	const uint8_t* B = (const uint8_t*)Q.value.bytes;
	const size_t N = Q.value.length;
	if (P != Bike) { if (Starts(Q, @"00000002-19CA")) [self press:ftms::boutons(B, N) on:int([Pods indexOfObject:P])]; }
	else if (Is(Q, 0x2AD2)) { const ftms::Mesure M = ftms::velo(B, N); bBikePower |= M.watts >= 0; Take(M); Turn(MsfTrainer::EState::Ready); }
	else if (Is(Q, 0x2A63))
	{
		ftms::Mesure M = ftms::puissance(B, N, Crank, FPlatformTime::Seconds());
		if (bBikePower) M.watts = -1; // une seule source de puissance a la fois
		Take(M);
		if (!bBikePower) Turn(MsfTrainer::EState::Ready);
	}
	else if (Is(Q, 0x2AD5) && N >= 4) { FScopeLock L(&Door); Now.Steepest = FMath::Max(0.01, int16_t(B[2] | B[3] << 8) * 0.001); }
	else if (Is(Q, 0x2AD9) && N >= 3 && B[0] == 0x80)
	{
		if (B[1] == 0) bMine = B[2] == 1;
		else if (B[2] == 5) bMine = false; // il a rendu les commandes a quelqu'un d'autre
		FScopeLock L(&Door);
		Now.bBrake = bMine;
	}
}

/** Dix messages par seconde, bouton enfonce ou non : on compte les appuis, et un appui long repete. */
- (void)press:(unsigned)B on:(int)K
{
	if (K < 0 || K > 3) return;
	Held[K] = B && B == Down[K] ? Held[K] + 1 : 0;
	const int D = B & 0xF000 ? 1 : B & 0x0F00 ? -1 : 0;
	if (B && (B != Down[K] || (D && Held[K] > 5 && Held[K] % 3 == 0)))
	{
		FScopeLock L(&Door);
		Now.Press = B;
		if (D) Now.Shifts += D;
		else if (B & 0xF0) ++Now.Looks;
		else ++Now.Autos;
	}
	Down[K] = B;
}

/** Quatre fois par seconde : transmettre la pente si elle a change, reprendre la main ou la liaison si elle s'est perdue. */
- (void)beat
{
	const double T = FPlatformTime::Seconds();
	double Quiet;
	uint8_t O[7];
	{ FScopeLock L(&Door); Quiet = T - Last; ftms::pente(O, FMath::Clamp(Wish.pente, 0.0, Now.Steepest), Wish.roulement, Wish.air); }
	if (!Bike || Bike.state != CBPeripheralStateConnected) return;
	if (Last > 0 && Quiet > 8 && T - AskedAt > 8) { AskedAt = T; [Hub cancelPeripheralConnection:Bike]; return; }
	if (!Brake) return;
	if (!bMine) { if (T - AskedAt > 3) [self ask]; return; }
	auto G = [](const uint8_t* X) { return int(int16_t(X[3] | X[4] << 8)); };
	const bool bNew = FMath::Abs(G(O) - G(Sent)) >= 5 || FMath::Abs(O[6] - Sent[6]) >= 3;
	if (T - SentAt < (bNew ? 0.45 : 5.0)) return;
	SentAt = T;
	FMemory::Memcpy(Sent, O, 7);
	[Bike writeValue:[NSData dataWithBytes:O length:7] forCharacteristic:Brake type:CBCharacteristicWriteWithResponse];
}

- (void)leave
{
	if (!bMine || Bike.state != CBPeripheralStateConnected) return;
	uint8_t O[7];
	ftms::pente(O, 0, boite::CRR, boite::AIR); // on rend le velo a plat
	[Bike writeValue:[NSData dataWithBytes:O length:7] forCharacteristic:Brake type:CBCharacteristicWriteWithResponse];
}
@end

static MsfOreille* Ear = nil;

bool MsfTrainer::Asking() { return Ear && CBManager.authorization == CBManagerAuthorizationNotDetermined; }

void MsfTrainer::Start(const FString& Id, double Fake)
{
	if (Fake > 0) { Pretend(Fake); return; }
	if (Ear) return;
	Ear = [[MsfOreille alloc] init];
	Ear->Known = Id.IsEmpty() ? nil : [Id.GetNSString() retain];
	Ear->Pods = [[NSMutableArray alloc] init];
	Ear->Line = dispatch_queue_create("jeu.massif.trainer", dispatch_queue_attr_make_with_autorelease_frequency(DISPATCH_QUEUE_SERIAL, DISPATCH_AUTORELEASE_FREQUENCY_WORK_ITEM));
	Turn(Asking() ? EState::Asking : EState::Search);
	Ear->Hub = [[CBCentralManager alloc] initWithDelegate:Ear queue:Ear->Line];
	Ear->Beat = dispatch_source_create(DISPATCH_SOURCE_TYPE_TIMER, 0, 0, Ear->Line);
	dispatch_source_set_timer(Ear->Beat, dispatch_time(DISPATCH_TIME_NOW, 0), 250 * NSEC_PER_MSEC, 50 * NSEC_PER_MSEC);
	dispatch_source_set_event_handler(Ear->Beat, ^{ [Ear beat]; });
	dispatch_resume(Ear->Beat);
}

void MsfTrainer::Stop()
{
	if (!Ear) return;
	dispatch_source_cancel(Ear->Beat);
	dispatch_sync(Ear->Line, ^{ [Ear leave]; });
	FPlatformProcess::Sleep(0.15f); // le temps que le message parte ; macOS coupe la liaison avec le jeu
}
#else
void MsfTrainer::Start(const FString&, double Fake) { if (Fake > 0) Pretend(Fake); }
void MsfTrainer::Stop() {}
bool MsfTrainer::Asking() { return false; }
#endif
