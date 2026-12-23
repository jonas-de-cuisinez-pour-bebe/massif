#pragma once
// Publier une seance sur Strava, avec l'application que le joueur s'est creee : son numero et son secret ne quittent le Mac que pour aller chez Strava.
// Independant d'Unreal : on peut l'essayer sans lancer le jeu, contre un faux serveur. Memoire geree a la main (pas d'ARC dans le moteur).
#import <AppKit/AppKit.h>
#import <Foundation/Foundation.h>
#import <Security/Security.h>
#include <arpa/inet.h>
#include <atomic>
#include <mutex>
#include <netinet/in.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <unistd.h>

namespace envoi
{
	/** Verrou : macOS veut l'accord du joueur pour relire les cles. Cles : il en manque une. Compte : reste a relier le compte. Navigateur : on attend la reponse du navigateur. */
	enum class Etape { Rien, Verrou, Cles, Compte, Navigateur, Pret, Envoi, Attente, EnLigne, Echec };
	struct Etat { Etape etape = Etape::Rien; std::string numero; bool secret = false; std::string pourquoi, adresse; bool deja = false; };
	struct Cles { std::string numero, secret, reprise, jeton; double jusqua = 0; };
	struct Sortie { std::string fichier, titre, texte, marque; };
	struct Reponse { int code = 0; NSDictionary* json = nil; bool reseau = true; }; // json : libere tout seul (autorelease)

	inline NSString* ns(const std::string& s) { NSString* r = [NSString stringWithUTF8String:s.c_str()]; return r ? r : @""; }
	inline std::string st(id s) { return [s isKindOfClass:[NSString class]] ? std::string([(NSString*)s UTF8String]) : [s respondsToSelector:@selector(stringValue)] ? std::string([[s stringValue] UTF8String]) : std::string(); }
	inline std::string url(const std::string& s) { NSMutableCharacterSet* c = [[[NSCharacterSet alphanumericCharacterSet] mutableCopy] autorelease]; [c addCharactersInString:@"-._~"]; NSString* r = [ns(s) stringByAddingPercentEncodingWithAllowedCharacters:c]; return st(r); }
	inline std::string hasard(int octets) { static const char* H = "0123456789abcdef"; std::string r; for (int k = 0; k < octets; ++k) { uint8_t b = 0; arc4random_buf(&b, 1); r += H[b >> 4]; r += H[b & 15]; } return r; }

	/** Le facteur : une seule file, un seul geste a la fois. */
	class Facteur
	{
	public:
		/** base : https://www.strava.com, ou l'adresse d'un faux serveur pour les essais ; muet : cycliste imaginaire, rien ne part chez Strava. */
		void ouvre(const std::string& b, bool m) { if (file) return; base = b; muet = m; file = dispatch_queue_create("massif.strava", DISPATCH_QUEUE_SERIAL); relit(false); }
		Etat etat() { std::lock_guard<std::mutex> v(porte); return e; }
		bool essai() const { return base.rfind("http://127.0.0.1", 0) == 0; }

		void relit(bool demande) { { std::lock_guard<std::mutex> v(porte); e = Etat(); } fais([this, demande] { charge(demande); }); }
		/** Un numero d'application (des chiffres) ou un secret (quarante signes) dans ce texte ? */
		bool prend(const std::string& brut)
		{
			std::string t; for (char c : brut) if (!isspace((unsigned char)c)) t += c;
			bool chiffres = !t.empty(), hexa = t.size() == 40;
			for (char c : t) { chiffres &= c >= '0' && c <= '9'; hexa &= isxdigit((unsigned char)c) != 0; }
			if (!hexa && !(chiffres && t.size() >= 3 && t.size() <= 9)) return false;
			fais([this, t, hexa] { (hexa ? cles.secret : cles.numero) = t; cles.reprise.clear(); cles.jeton.clear(); garde(); range(); });
			return true;
		}
		void relie() { laisse = false; fais([this] { accord(); }); }
		void annule() { laisse = true; }
		void publie(const Sortie& s) { fais([this, s] { envoie(s); }); }
		void efface() { fais([this] { retire(); }); }
		/** Attend la fin du geste en cours. */
		void attend() { if (file) dispatch_sync(file, ^{}); }

	private:
		std::mutex porte; Etat e; Cles cles; std::string base; bool muet = false; dispatch_queue_t file = nullptr; std::atomic<bool> laisse{ false };

		template <class F> void fais(F f) { if (file) dispatch_async(file, ^{ @autoreleasepool { f(); } }); }
		void dis(Etape x, const std::string& pourquoi = "") { std::lock_guard<std::mutex> v(porte); e.etape = x; e.pourquoi = pourquoi; e.numero = cles.numero; e.secret = !cles.secret.empty(); if (x != Etape::EnLigne) { e.adresse.clear(); e.deja = false; } }
		void range() { dis(cles.numero.empty() || cles.secret.empty() ? Etape::Cles : cles.reprise.empty() ? Etape::Compte : Etape::Pret); }

		// --- Le trousseau de macOS : une seule fiche, avec les cles et l'accord
		NSString* fiche() const { return essai() ? @"jeu.massif.strava.essai" : @"jeu.massif.strava"; }
		NSDictionary* cherche() const { return @{ (id)kSecClass: (id)kSecClassGenericPassword, (id)kSecAttrService: fiche(), (id)kSecAttrAccount: @"strava" }; }
		static OSStatus calme(bool demande, OSStatus (^geste)(void))
		{
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
			Boolean avant = true; SecKeychainGetUserInteractionAllowed(&avant); SecKeychainSetUserInteractionAllowed(demande);
			const OSStatus r = geste(); SecKeychainSetUserInteractionAllowed(avant); return r;
#pragma clang diagnostic pop
		}
		void charge(bool demande)
		{
			NSMutableDictionary* q = [[cherche() mutableCopy] autorelease]; q[(id)kSecReturnData] = @YES;
			__block CFTypeRef d = nullptr;
			const OSStatus r = calme(demande, ^OSStatus{ return SecItemCopyMatching((CFDictionaryRef)q, &d); });
			if (r != errSecSuccess && r != errSecItemNotFound) { dis(Etape::Verrou, demande ? "macOS a refusé." : ""); return; }
			cles = Cles();
			if (d)
			{
				NSDictionary* j = [NSJSONSerialization JSONObjectWithData:(NSData*)d options:0 error:nil];
				if ([j isKindOfClass:[NSDictionary class]]) { cles.numero = st(j[@"numero"]); cles.secret = st(j[@"secret"]); cles.reprise = st(j[@"reprise"]); cles.jeton = st(j[@"jeton"]); cles.jusqua = [j[@"jusqua"] doubleValue]; }
				CFRelease(d);
			}
			range();
		}
		void garde()
		{
			NSData* d = [NSJSONSerialization dataWithJSONObject:@{ @"numero": ns(cles.numero), @"secret": ns(cles.secret), @"reprise": ns(cles.reprise), @"jeton": ns(cles.jeton), @"jusqua": @(cles.jusqua) } options:0 error:nil];
			calme(true, ^OSStatus{
				OSStatus r = SecItemUpdate((CFDictionaryRef)cherche(), (CFDictionaryRef)@{ (id)kSecValueData: d });
				if (r == errSecItemNotFound) { NSMutableDictionary* q = [[cherche() mutableCopy] autorelease]; q[(id)kSecValueData] = d; q[(id)kSecAttrLabel] = @"Massif : publication sur Strava"; r = SecItemAdd((CFDictionaryRef)q, nullptr); }
				return r; });
		}

		// --- Le reseau : une demande, une reponse
		Reponse demande(const std::string& adresse, const char* methode, NSData* corps, NSString* genre, const std::string& jeton, NSString* cle = nil)
		{
			NSMutableURLRequest* q = [NSMutableURLRequest requestWithURL:[NSURL URLWithString:ns(adresse)] cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:30];
			q.HTTPMethod = @(methode); q.HTTPBody = corps;
			if (genre) [q setValue:genre forHTTPHeaderField:@"Content-Type"];
			if (!jeton.empty()) [q setValue:[@"Bearer " stringByAppendingString:ns(jeton)] forHTTPHeaderField:@"Authorization"];
			if (cle) [q setValue:cle forHTTPHeaderField:@"Authorization"];
			static NSURLSession* session = [[NSURLSession sessionWithConfiguration:[NSURLSessionConfiguration ephemeralSessionConfiguration]] retain];
			__block NSData* recu = nil; __block NSInteger code = 0;
			dispatch_semaphore_t fini = dispatch_semaphore_create(0);
			[[session dataTaskWithRequest:q completionHandler:^(NSData* d, NSURLResponse* r, NSError*) { recu = [d retain]; code = [r isKindOfClass:[NSHTTPURLResponse class]] ? ((NSHTTPURLResponse*)r).statusCode : 0; dispatch_semaphore_signal(fini); }] resume];
			dispatch_semaphore_wait(fini, DISPATCH_TIME_FOREVER); dispatch_release(fini);
			Reponse p; p.code = int(code); p.reseau = code != 0;
			if (recu.length) { id j = [NSJSONSerialization JSONObjectWithData:recu options:0 error:nil]; if ([j isKindOfClass:[NSDictionary class]]) p.json = j; }
			[recu release];
			return p;
		}
		Reponse formulaire(const std::string& adresse, std::initializer_list<std::pair<const char*, std::string>> l)
		{
			std::string c; for (const auto& x : l) { if (!c.empty()) c += '&'; c += x.first; c += '='; c += url(x.second); }
			return demande(adresse, "POST", [NSData dataWithBytes:c.data() length:c.size()], @"application/x-www-form-urlencoded", "");
		}
		static std::string souci(const Reponse& r)
		{
			if (!r.reseau) return "Strava ne répond pas : vérifie le réseau.";
			if (r.code == 429) return "Strava demande de patienter un quart d'heure.";
			if (r.code == 403) return "Strava refuse : l'abonnement ou l'application n'est plus valable.";
			if (r.code >= 500) return "Strava est en panne, réessaie dans un moment.";
			return "Strava a refusé (" + std::to_string(r.code) + ").";
		}
		bool jetons(const Reponse& r)
		{
			if (r.code != 200 || st(r.json[@"access_token"]).empty()) return false;
			cles.jeton = st(r.json[@"access_token"]); cles.reprise = st(r.json[@"refresh_token"]); cles.jusqua = [r.json[@"expires_at"] doubleValue]; garde(); return true;
		}
		/** Un jeton encore bon pour quelques minutes. */
		bool frais(Reponse& r)
		{
			if (!cles.jeton.empty() && cles.jusqua > [[NSDate date] timeIntervalSince1970] + 300) return true;
			r = formulaire(base + "/oauth/token", { { "client_id", cles.numero }, { "client_secret", cles.secret }, { "grant_type", "refresh_token" }, { "refresh_token", cles.reprise } });
			return jetons(r);
		}

		// --- L'accord : le joueur dit oui dans son navigateur, qui revient vers une porte ouverte juste pour lui sur ce Mac
		void accord()
		{
			dis(Etape::Navigateur);
			const int s = socket(AF_INET, SOCK_STREAM, 0); int un = 1; setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &un, sizeof un);
			sockaddr_in a = {}; a.sin_family = AF_INET; a.sin_addr.s_addr = htonl(INADDR_LOOPBACK); a.sin_port = 0; socklen_t n = sizeof a;
			if (s < 0 || bind(s, (sockaddr*)&a, sizeof a) || listen(s, 4) || getsockname(s, (sockaddr*)&a, &n)) { if (s >= 0) close(s); dis(Etape::Echec, "Impossible d'attendre la réponse du navigateur."); return; }
			const std::string retour = "http://127.0.0.1:" + std::to_string(ntohs(a.sin_port)) + "/massif", cachet = hasard(16);
			const std::string page = base + "/oauth/authorize?client_id=" + url(cles.numero) + "&response_type=code&approval_prompt=auto&scope=" + url("read,activity:write") + "&state=" + cachet + "&redirect_uri=" + url(retour);
			if (essai()) dispatch_async(dispatch_get_global_queue(QOS_CLASS_DEFAULT, 0), ^{ @autoreleasepool { demande(page, "GET", nil, nil, ""); } });
			else dispatch_async(dispatch_get_main_queue(), ^{ [[NSWorkspace sharedWorkspace] openURL:[NSURL URLWithString:ns(page)]]; });
			std::string code, refus, portee; bool vu = false;
			for (int k = 0; k < 900 && !laisse && !vu; ++k) // trois minutes
			{
				pollfd p = { s, POLLIN, 0 }; if (poll(&p, 1, 200) <= 0) continue;
				const int c = accept(s, nullptr, nullptr); if (c < 0) continue;
				timeval d = { 2, 0 }; setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &d, sizeof d); setsockopt(c, SOL_SOCKET, SO_NOSIGPIPE, &un, sizeof un);
				char b[4096]; const ssize_t l = recv(c, b, sizeof b - 1, 0); const std::string q(b, l > 0 ? size_t(l) : 0), ligne = q.substr(0, q.find("\r\n"));
				const bool nous = ligne.rfind("GET /massif?", 0) == 0;
				if (nous)
				{
					NSURLComponents* u = [NSURLComponents componentsWithString:[@"http://127.0.0.1" stringByAppendingString:ns(ligne.substr(4, ligne.rfind(' ') - 4))]];
					std::string etat; for (NSURLQueryItem* i in u.queryItems) { const std::string v = st(i.value); if ([i.name isEqual:@"code"]) code = v; else if ([i.name isEqual:@"state"]) etat = v; else if ([i.name isEqual:@"scope"]) portee = v; else if ([i.name isEqual:@"error"]) refus = v; }
					if (etat != cachet) { code.clear(); refus.clear(); } else vu = true; // une autre page a frappe a la porte : on ne l'ecoute pas
				}
				const std::string t = !nous || !vu ? "Rien à voir ici." : code.empty() ? "D'accord, rien n'est relié. Tu peux revenir au jeu." : "C'est relié. Tu peux revenir au jeu.";
				const std::string h = "<!doctype html><html lang=fr><meta charset=utf-8><title>Massif</title><body style=\"margin:0;height:100vh;display:grid;place-items:center;background:#F4E3BE;color:#2B1A12;font:600 28px Georgia,serif\"><p>" + t + "</p></body></html>";
				const std::string o = std::string(vu ? "HTTP/1.1 200 OK" : "HTTP/1.1 404 Not Found") + "\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nConnection: close\r\nContent-Length: " + std::to_string(h.size()) + "\r\n\r\n" + h;
				send(c, o.data(), o.size(), 0); close(c);
			}
			close(s);
			if (laisse) { range(); return; }
			if (!vu) { dis(Etape::Echec, "Pas de réponse du navigateur au bout de trois minutes."); return; }
			if (code.empty()) { dis(Etape::Echec, "Tu n'as pas donné ton accord."); return; }
			if (portee.find("activity:write") == std::string::npos) { dis(Etape::Echec, "Laisse coché le droit d'envoyer des activités."); return; }
			const Reponse r = formulaire(base + "/oauth/token", { { "client_id", cles.numero }, { "client_secret", cles.secret }, { "code", code }, { "grant_type", "authorization_code" } });
			if (!jetons(r)) { dis(Etape::Echec, r.reseau && r.code < 500 && r.code != 429 ? "Strava ne reconnaît pas le numéro ou le secret." : souci(r)); return; }
			range();
		}

		// --- L'envoi
		void envoie(const Sortie& s)
		{
			if (muet && !essai()) { dis(Etape::Echec, "Cycliste imaginaire : rien ne part chez Strava."); return; }
			dis(Etape::Envoi);
			Reponse r;
			if (!frais(r)) { if (r.reseau && r.code < 500 && r.code != 429) { cles.reprise.clear(); cles.jeton.clear(); garde(); dis(Etape::Compte, "L'accord a été retiré : relie à nouveau ton compte."); } else dis(Etape::Echec, souci(r)); return; }
			NSData* f = [NSData dataWithContentsOfFile:ns(s.fichier)];
			if (!f.length) { dis(Etape::Echec, "Le fichier de la séance a disparu."); return; }
			const std::string borne = "massif" + hasard(12); NSMutableData* c = [NSMutableData data];
			auto met = [&](const std::string& x) { [c appendBytes:x.data() length:x.size()]; };
			// Pas de champ « trainer » : Strava y met l'etiquette « Cyclisme en salle », qui cache la carte
			const std::pair<const char*, std::string> champs[] = { { "data_type", "tcx" }, { "sport_type", "VirtualRide" }, { "name", s.titre }, { "description", s.texte }, { "external_id", s.marque } };
			for (const auto& x : champs) met("--" + borne + "\r\nContent-Disposition: form-data; name=\"" + x.first + "\"\r\n\r\n" + x.second + "\r\n");
			met("--" + borne + "\r\nContent-Disposition: form-data; name=\"file\"; filename=\"" + s.marque + ".tcx\"\r\nContent-Type: application/xml\r\n\r\n"); [c appendData:f]; met("\r\n--" + borne + "--\r\n");
			r = demande(base + "/api/v3/uploads", "POST", c, ns("multipart/form-data; boundary=" + borne), cles.jeton);
			if (r.code == 401) { cles.jeton.clear(); cles.reprise.clear(); garde(); dis(Etape::Compte, "L'accord a été retiré : relie à nouveau ton compte."); return; }
			if (r.code != 201 && r.code != 200 && !(r.json && r.json[@"error"])) { dis(Etape::Echec, souci(r)); return; }
			const std::string id = st(r.json[@"id_str"]).empty() ? st(r.json[@"id"]) : st(r.json[@"id_str"]);
			for (int k = 0; k < 45; ++k) // au plus une question par seconde, comme Strava le demande
			{
				if (fini(r)) return;
				dis(Etape::Attente);
				[NSThread sleepForTimeInterval:essai() ? 0.2 : k < 5 ? 1.2 : 2.5];
				const Reponse q = demande(base + "/api/v3/uploads/" + url(id), "GET", nil, nil, cles.jeton);
				if (q.code == 200 || (q.json && q.json[@"error"])) r = q;
			}
			dis(Etape::Echec, "Strava met du temps : la sortie apparaîtra peut-être toute seule.");
		}
		/** Vrai si Strava a tranche : en ligne, deja en ligne, ou refusee. */
		bool fini(const Reponse& r)
		{
			const std::string faute = st(r.json[@"error"]), sortie = st(r.json[@"activity_id"]);
			std::string n = sortie; bool deja = false;
			if (n.empty() && faute.find("duplicate") != std::string::npos)
			{
				// « seance.tcx duplicate of activity 1234 », parfois avec un lien a la place du numero
				deja = true; size_t k = faute.size(); while (k > 0 && !isdigit((unsigned char)faute[k - 1])) --k; size_t d = k; while (d > 0 && isdigit((unsigned char)faute[d - 1])) --d; n = faute.substr(d, k - d);
			}
			if (!n.empty() || deja) { dis(Etape::EnLigne); std::lock_guard<std::mutex> v(porte); e.adresse = n.empty() ? base + "/athlete/training" : base + "/activities/" + n; e.deja = deja; return true; }
			if (!faute.empty()) { dis(Etape::Echec, "Strava n'a pas su lire la séance."); return true; }
			return false;
		}

		/** Retire l'accord chez Strava, puis oublie tout. */
		void retire()
		{
			if (!cles.reprise.empty())
			{
				const std::string c = "token=" + url(cles.reprise) + "&token_type_hint=refresh_token", q = cles.numero + ":" + cles.secret;
				demande(base + "/oauth/revoke", "POST", [NSData dataWithBytes:c.data() length:c.size()], @"application/x-www-form-urlencoded", "", [@"Basic " stringByAppendingString:[[NSData dataWithBytes:q.data() length:q.size()] base64EncodedStringWithOptions:0]]);
			}
			calme(true, ^OSStatus{ return SecItemDelete((CFDictionaryRef)cherche()); });
			cles = Cles(); range();
		}
	};
}
