// Joue une courte séance au clavier dans WebKit, le moteur de Safari, sans rien montrer : départ, route, question, bilan, affiche, photos, fichier d'activité. Il faut macOS, et une carte graphique libre.
//   swiftc -O Web/essais/safari.swift -o /tmp/safari && /tmp/safari 'http://localhost:8791/?discret' images/      (serveur : Web/outils/sert.mjs)
import Cocoa
import WebKit

setvbuf(stdout, nil, _IOLBF, 0)
guard CommandLine.arguments.count == 3 else { print("safari <adresse> <dossier>"); exit(2) }
let adresse = URL(string: CommandLine.arguments[1])!, sortie = CommandLine.arguments[2]
try FileManager.default.createDirectory(atPath: sortie, withIntermediateDirectories: true)
var fautes = 0
func note(_ quoi: String, _ juste: Bool, _ vu: String = "") { if !juste { fautes += 1 }; print("  \(juste ? "ok  " : "FAUX") \(quoi)\(vu.isEmpty ? "" : " : \(vu)")") }

final class Oreille: NSObject, WKNavigationDelegate, WKScriptMessageHandler {
  func userContentController(_ c: WKUserContentController, didReceive m: WKScriptMessage) { note("la page se plaint", false, String(String(describing: m.body).prefix(600))) }
  func webView(_ w: WKWebView, didFailProvisionalNavigation n: WKNavigation!, withError e: Error) { print("pas de serveur ? \(e.localizedDescription)"); exit(1) }
  func webViewWebContentProcessDidTerminate(_ w: WKWebView) { print("la page s'est arrêtée"); exit(1) }
}

// Une fenêtre cachée bride ses minuteries à une par seconde et fige ses transitions : ici, c'est l'essai qui fait avancer les unes, et il coupe les autres.
let AVANT = """
const dit = t => webkit.messageHandlers.dit.postMessage(t);
for (const k of ['warn', 'error']) { const f = console[k]; console[k] = (...a) => { dit(k + ' ' + a.map(x => x?.stack ? x + ' ' + x.stack : String(x)).join(' ')); f.apply(console, a); }; }
addEventListener('error', e => dit(e.message + ' ' + e.filename + ':' + e.lineno)); addEventListener('unhandledrejection', e => dit('promesse refusée ' + e.reason));
let n = 1, images = [], minutes = [], vue = 0;
window.requestAnimationFrame = f => { images.push(f); return ++n; };
window.setTimeout = (f, ms = 0, ...a) => { minutes.push({ t: performance.now() + ms, f, a, id: ++n }); return n; };
window.clearTimeout = id => { minutes = minutes.filter(x => x.id !== id); };
window.pompe = () => {
  const t = performance.now(); for (const x of minutes.filter(x => x.t <= t)) { minutes.splice(minutes.indexOf(x), 1); x.f(...x.a); }
  if (t - vue > 15.5) { vue = t; const L = images; images = []; for (const f of L) f(t); }
};
for (const [k, v] of [['hidden', false], ['visibilityState', 'visible']]) Object.defineProperty(document, k, { get: () => v });
addEventListener('DOMContentLoaded', () => { const e = document.createElement('style'); e.textContent = '* { transition: none !important; animation: none !important }'; document.head.append(e); });
"""

let app = NSApplication.shared; app.setActivationPolicy(.prohibited)
let reglages = WKWebViewConfiguration(), oreille = Oreille()
reglages.preferences.inactiveSchedulingPolicy = .none; reglages.websiteDataStore = .nonPersistent(); reglages.userContentController.add(oreille, name: "dit")
reglages.userContentController.addUserScript(WKUserScript(source: AVANT, injectionTime: .atDocumentStart, forMainFrameOnly: true))
let cadre = NSRect(x: 0, y: 0, width: 1470, height: 860), page = WKWebView(frame: cadre, configuration: reglages); page.navigationDelegate = oreille
let fenetre = NSWindow(contentRect: cadre, styleMask: [.borderless], backing: .buffered, defer: false); fenetre.contentView = page; fenetre.setFrameOrigin(NSPoint(x: -30000, y: -30000)); fenetre.orderBack(nil)

func js(_ code: String) async throws -> Any? { try await page.callAsyncJavaScript(code, arguments: [:], in: nil, contentWorld: .page) }
func texte(_ code: String) async throws -> String { try await js("return String(\(code))") as? String ?? "" }
func vrai(_ code: String) async throws -> Bool { try await texte("!!(\(code))") == "true" }
func dors(_ s: Double) async throws { try await Task.sleep(nanoseconds: UInt64(s * 1e9)) }
func attend(_ code: String, _ s: Double) async throws -> Bool { let debut = Date(); while Date().timeIntervalSince(debut) < s { if try await vrai(code) { return true }; try await dors(0.1) }; return false }
func touche(_ t: String) async throws { _ = try await js("for (const n of ['keydown', 'keyup']) dispatchEvent(new KeyboardEvent(n, { key: '\(t)', code: '\(t)', bubbles: true })); return 1"); try await dors(0.4) }
func ecrit(_ nom: String, _ d: Data) throws { try d.write(to: URL(fileURLWithPath: "\(sortie)/\(nom)")) }
/** Ce que montre la page. */
func photo(_ nom: String) async throws { let i = try await page.takeSnapshot(configuration: nil); if let t = i.tiffRepresentation, let d = NSBitmapImageRep(data: t)?.representation(using: .jpeg, properties: [.compressionFactor: 0.9]) { try ecrit(nom, d) } }
/** Une image faite par le jeu. */
func tirage(_ nom: String, _ quoi: String) async throws -> Bool {
  let u = try await js("const b = \(quoi)?.blob; if (!b) return ''; return await new Promise(r => { const f = new FileReader(); f.onload = () => r(f.result); f.readAsDataURL(b); })") as? String ?? ""
  guard let v = u.firstIndex(of: ","), let d = Data(base64Encoded: String(u[u.index(after: v)...])) else { return false }
  try ecrit(nom, d); return d.count > 100_000
}

Task { @MainActor in while true { _ = try? await js("window.pompe?.(); return 1"); try await Task.sleep(nanoseconds: 3_000_000) } }
Task { @MainActor in
  do {
    page.load(URLRequest(url: adresse))
    guard try await attend("window.massif?.etat >= 2", 60), try await vrai("massif.etat === 2") else { print("le jeu ne s'ouvre pas : \(try await texte("window.massif?.affiche.texte"))"); exit(1) }
    print(try await texte("massif.notes.join('\\n')")); note("sans Bluetooth, il dit où aller", try await vrai("massif.pilote.ligne().texte.includes('Chrome ou Edge')")); try await photo("1_depart.jpg")
    for _ in 0..<8 { try await touche("ArrowUp") }
    try await dors(2); note("il roule au clavier", try await vrai("massif.moi.watts > 200 && massif.moi.V > 3"), try await texte("Math.round(massif.moi.watts) + ' W, ' + (massif.moi.V * 3.6).toFixed(1) + ' km/h, ' + Math.round(massif.is) + ' images par seconde'"))
    _ = try await js("massif.accelere(400); return 1"); try await dors(1); try await photo("2_route.jpg")
    try await touche("Escape"); note("la question", try await vrai("massif.fin.page === 1 && massif.fin.boutons[0] === 'finir'")); try await photo("3_question.jpg")
    try await touche("Enter"); note("l'affiche et les trois photos", try await attend("massif.fin.tirage === 1 && massif.fin.tirages.length === 3", 30)); try await dors(0.5); try await photo("4_bilan.jpg")
    note("le bilan", try await vrai("massif.fin.bilan.km > 2 && massif.fin.boutons.includes('fichiers')"), try await texte("massif.fin.titre + ', ' + massif.fin.bilan.km.toFixed(2) + ' km'"))
    note("l'affiche", try await tirage("affiche.jpg", "massif.fin.affiche")); note("une photo", try await tirage("photo-1.jpg", "massif.fin.tirages[0]"))
    let t = try await texte("massif.fin.tcx()"); try ecrit("seance.tcx", Data(t.utf8)); note("le fichier d'activité", t.contains("<TrainingCenterDatabase") && t.count > 50_000)
    note("la sortie est gardée", try await vrai("massif.memoire.lit()?.finie === true"))
    try await touche("Escape"); try await dors(1); note("il reprend la route", try await vrai("massif.fin.page === 0"))
    print(fautes > 0 ? "\(fautes) erreur(s)" : "Le jeu est juste dans WebKit."); exit(fautes > 0 ? 1 : 0)
  } catch { print("ERREUR \(error)"); exit(1) }
}
app.run()
