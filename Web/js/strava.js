// Publier une séance sur Strava, avec l'application que le joueur s'est créée : son numéro et son secret restent dans ce navigateur et ne partent que chez Strava. Portage de MsfEnvoi.h.
export const RIEN = 0, CLES = 1, COMPTE = 2, NAVIGATEUR = 3, PRET = 4, ENVOI = 5, ATTENTE = 6, EN_LIGNE = 7, ECHEC = 8;
const attend = s => new Promise(r => setTimeout(r, s * 1000)), hasard = n => [...crypto.getRandomValues(new Uint8Array(n))].map(b => b.toString(16).padStart(2, '0')).join('');
/** La page qui reçoit la réponse de Strava ; son domaine est celui à donner comme « domaine de rappel ». */
export const RETOUR = () => new URL('strava.html', document.baseURI).href;
/** L'envoi direct demande au joueur sa clé secrète : on ne la réclame que si la page vient de son propre ordinateur, jamais depuis un site public. */
export const CHEZ_LUI = ['localhost', '127.0.0.1', '[::1]'].includes(location.hostname);

export class Facteur {
  /** garde : là où les clés sont retenues, { lit(nom), ecrit(nom, valeur) } ; muet : cycliste imaginaire, rien ne part. */
  constructor(garde, base = 'https://www.strava.com') { this.garde = garde; this.base = base; this.muet = false; this.cles = garde.lit('strava') ?? {}; this.etape = RIEN; this.pourquoi = ''; this.adresse = ''; this.deja = false; }
  dis(e, pourquoi = '') { this.etape = e; this.pourquoi = pourquoi; if (e !== EN_LIGNE) { this.adresse = ''; this.deja = false; } }
  range() { const { numero, secret, reprise } = this.cles; this.dis(!numero || !secret ? CLES : !reprise ? COMPTE : PRET); }
  retient() { this.garde.ecrit('strava', this.cles); }
  /** Une nouvelle séance : l'envoi de la précédente est oublié. */
  commence(muet) { this.muet = muet; this.cles = this.garde.lit('strava') ?? {}; this.range(); }
  /** Oublie tout, et retire l'accord chez Strava. */
  oublie() {
    const { numero, secret, reprise } = this.cles; this.cles = {}; this.garde.ecrit('strava', null); this.range();
    if (reprise && !this.muet) this.demande('/oauth/revoke', { method: 'POST', headers: { Authorization: 'Basic ' + btoa(`${numero}:${secret}`) }, body: new URLSearchParams({ token: reprise, token_type_hint: 'refresh_token' }) });
  }
  /** Un numéro d'application (des chiffres) ou un secret (quarante signes) dans ce texte ? */
  prend(brut) {
    const t = brut.replace(/\s+/g, ''), secret = /^[0-9a-f]{40}$/i.test(t);
    if (!secret && !/^\d{3,9}$/.test(t)) return false;
    this.cles = { ...this.cles, [secret ? 'secret' : 'numero']: t, reprise: '', jeton: '' }; this.retient(); this.range(); return true;
  }

  // --- Le réseau : une demande, une réponse
  async demande(chemin, quoi) {
    try { const r = await fetch(this.base + chemin, { credentials: 'omit', referrerPolicy: 'no-referrer', cache: 'no-store', signal: AbortSignal.timeout(30000), ...quoi }); let json = {}; try { json = await r.json() ?? {}; } catch { /* pas de texte lisible */ } return { code: r.status, json }; }
    catch { return { code: 0, json: {} }; }
  }
  formulaire(champs) { return this.demande('/oauth/token', { method: 'POST', body: new URLSearchParams(champs) }); }
  souci({ code }) {
    if (!code) return 'Strava ne répond pas : vérifie le réseau.';
    if (code === 429) return "Strava demande de patienter un quart d'heure.";
    if (code === 403) return "Strava refuse : l'abonnement ou l'application n'est plus valable.";
    if (code >= 500) return 'Strava est en panne, réessaie dans un moment.';
    return `Strava a refusé (${code}).`;
  }
  jetons({ code, json }) {
    if (code !== 200 || !json.access_token) return false;
    Object.assign(this.cles, { jeton: json.access_token, reprise: json.refresh_token, jusqua: json.expires_at }); this.retient(); return true;
  }

  /** L'accord : le joueur dit oui dans une fenêtre de Strava, qui revient vers strava.html. À appeler depuis un clic ou une touche. */
  async relie() {
    if (this.muet) { this.dis(ECHEC, 'Cycliste imaginaire : rien ne part chez Strava.'); return; }
    const { numero, secret } = this.cles, cachet = hasard(16), voix = new BroadcastChannel('massif-strava');
    const f = window.open(`${this.base}/oauth/authorize?${new URLSearchParams({ client_id: numero, response_type: 'code', approval_prompt: 'auto', scope: 'read,activity:write', state: cachet, redirect_uri: RETOUR() })}`, 'strava', 'width=620,height=820');
    if (!f) { voix.close(); this.dis(ECHEC, "Le navigateur a bloqué la fenêtre de Strava : autorise-la, puis réessaie."); return; }
    this.dis(NAVIGATEUR);
    const r = await new Promise(fini => {
      this.annule = () => fini({ laisse: true }); setTimeout(() => fini({}), 180000);
      voix.onmessage = e => { if (e.data?.state === cachet) fini({ vu: true, ...e.data }); }; // une autre page a pu parler : on ne l'écoute pas
    });
    voix.close(); this.annule = null;
    if (r.laisse) { try { f.close(); } catch { /* déjà fermée */ } this.range(); return; }
    if (!r.vu) { this.dis(ECHEC, 'Pas de réponse de Strava au bout de trois minutes.'); return; }
    if (!r.code) { this.dis(ECHEC, "Tu n'as pas donné ton accord."); return; }
    if (!String(r.scope).includes('activity:write')) { this.dis(ECHEC, "Laisse coché le droit d'envoyer des activités."); return; }
    const j = await this.formulaire({ client_id: numero, client_secret: secret, code: r.code, grant_type: 'authorization_code' });
    if (this.jetons(j)) this.range(); else this.dis(ECHEC, j.code && j.code < 500 && j.code !== 429 ? 'Strava ne reconnaît pas le numéro ou le secret.' : this.souci(j));
  }

  /** L'envoi. fichier : le TCX ; marque : ce qui empêche Strava de la compter deux fois. */
  async publie({ fichier, titre, texte, marque }) {
    if (this.muet) { this.dis(ECHEC, 'Cycliste imaginaire : rien ne part chez Strava.'); return; }
    if (this.etape === ENVOI || this.etape === ATTENTE) return;
    this.dis(ENVOI);
    const { cles } = this, perdu = () => { cles.jeton = cles.reprise = ''; this.retient(); this.dis(COMPTE, "L'accord a été retiré : relie à nouveau ton compte."); };
    if (!cles.jeton || !(cles.jusqua > Date.now() / 1000 + 300)) {
      const r = await this.formulaire({ client_id: cles.numero, client_secret: cles.secret, grant_type: 'refresh_token', refresh_token: cles.reprise });
      if (!this.jetons(r)) { if (r.code && r.code < 500 && r.code !== 429) perdu(); else this.dis(ECHEC, this.souci(r)); return; }
    }
    const headers = { Authorization: `Bearer ${cles.jeton}` }, corps = new FormData();
    // Pas de champ « trainer » : Strava y met l'étiquette « Cyclisme en salle », qui cache la carte.
    for (const [k, v] of Object.entries({ data_type: 'tcx', sport_type: 'VirtualRide', name: titre, description: texte, external_id: marque })) corps.append(k, v);
    corps.append('file', new Blob([fichier], { type: 'application/xml' }), marque + '.tcx');
    let r = await this.demande('/api/v3/uploads', { method: 'POST', body: corps, headers });
    if (r.code === 401) { perdu(); return; }
    if (r.code !== 201 && r.code !== 200 && !r.json.error) { this.dis(ECHEC, this.souci(r)); return; }
    const id = r.json.id_str ?? r.json.id;
    for (let k = 0; k < 45; ++k) { // au plus une question par seconde, comme Strava le demande
      if (this.fini(r)) return;
      this.dis(ATTENTE); await attend(k < 5 ? 1.2 : 2.5);
      const q = await this.demande(`/api/v3/uploads/${encodeURIComponent(id)}`, { headers });
      if (q.code === 200 || q.json.error) r = q;
    }
    this.dis(ECHEC, 'Strava met du temps : la sortie apparaîtra peut-être toute seule.');
  }
  /** Vrai si Strava a tranché : en ligne, déjà en ligne, ou refusée. */
  fini({ json }) {
    const faute = json.error ?? ''; let n = json.activity_id ? String(json.activity_id) : '', deja = false;
    if (!n && faute.includes('duplicate')) { deja = true; n = faute.match(/\d+(?=\D*$)/)?.[0] ?? ''; } // « seance.tcx duplicate of activity 1234 », parfois avec un lien à la place du numéro
    if (n || deja) { this.dis(EN_LIGNE); this.adresse = this.base + (n ? '/activities/' + n : '/athlete/training'); this.deja = deja; return true; }
    if (faute) { this.dis(ECHEC, "Strava n'a pas su lire la séance."); return true; }
    return false;
  }
}
