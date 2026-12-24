# Massif dans le navigateur

La même île, sans rien installer : une page web de moins de 25 Mo. Le monde n'est pas refait à la main, il est exporté du jeu Unreal ; la physique, la boîte de vitesses, l'arrêt et le fichier d'activité donnent les mêmes nombres.

*In short: the browser version of Massif. The world is exported from the Unreal build, drawn with Three.js (WebGL 2), and ridden with a Web Bluetooth trainer or the keyboard. No build step, no dependency to install.*

## Jouer

**<https://jonas-de-cuisinez-pour-bebe.github.io/massif/>**

Il faut un ordinateur, et Chrome ou Edge pour le home trainer : Safari et Firefox n'ont pas le Bluetooth. Au clavier, le jeu marche aussi dans Safari.

Essayé sur un MacBook Air M5, avec Chrome et avec le moteur de Safari. Dans Chrome, un tour complet de l'île donne 60 images par seconde, sans une seule en retard. Firefox, Edge et les autres ordinateurs n'ont pas été essayés.

Pour lancer le jeu depuis ton ordinateur, avec [Node.js](https://nodejs.org) :

```bash
node Web/outils/sert.mjs
```

Puis ouvre <http://localhost:8791/>. Tout est fait de fichiers simples : n'importe quel hébergement en HTTPS convient aussi.

**Strava.** L'envoi direct demande la clé secrète de ton application Strava. Le jeu ne la réclame que lancé depuis ton ordinateur. Sur la page publique, il prépare le fichier et la description, et tu les déposes toi-même.

Les touches sont celles du jeu, plus **R** pour relier le home trainer.

**Le home trainer.** Clique sur « Relier un home trainer », ou appuie sur **R**, et choisis-le dans la petite fenêtre du navigateur. Ferme d'abord les autres applications qui s'en servent. La toute première fois, macOS demande aussi si Chrome peut utiliser le Bluetooth : accepte. Les boutons d'un Zwift Click se relient de la même façon, juste après.

Pas encore essayé avec un vrai home trainer : seulement avec un faux, qui envoie les mêmes messages que celui du jeu Unreal.

Chrome oublie l'appareil dès que la page se ferme : il faut refaire ce geste à chaque ouverture. En cours de séance, le jeu se reconnecte seul. Pour s'en passer, un réglage expérimental existe : « Use the new permissions backend for Web Bluetooth », dans `chrome://flags`. Le jeu sait s'en servir, mais ce réglage n'a pas été essayé non plus.

**Sans vélo sous la main**, un cycliste imaginaire fait l'essai : <https://jonas-de-cuisinez-pour-bebe.github.io/massif/?trainer=160>. Avec `&pauses=20:29:35`, il s'arrête à la vingtième seconde, repart à la vingt-neuvième et s'arrête à la trente-cinquième.

## Ce qui change

| | Version Unreal | Navigateur |
|---|---|---|
| Fin de séance | un dossier dans Images | « Télécharger la sortie » donne un seul fichier zip : affiche, photos, `seance.tcx`, description |
| Clés Strava | trousseau de macOS | dans ce navigateur, et seulement si le jeu est lancé depuis ton ordinateur |
| Sortie interrompue | fichier enregistré chaque minute | gardée dans le navigateur, proposée à la prochaine ouverture ; les trois dernières au plus |
| Onglet caché | | la sortie continue, sans rien dessiner |
| Netteté | fixe | mesurée à l'ouverture, puis elle s'adapte pour garder 60 images par seconde |
| Image | une ombre douce au fond des recoins | la même lumière et les mêmes couleurs, sans cette ombre |
| Batterie faible | | sous 20 %, Chrome limite toutes les pages à 30 images par seconde : branche l'ordinateur |

Rien ne part ailleurs que chez Strava, et seulement si tu le demandes. GitHub, qui héberge la page publique, [note l'adresse IP des visiteurs](https://docs.github.com/en/pages/getting-started-with-github-pages/what-is-github-pages) pour sa sécurité.

## La mise en ligne

À chaque envoi sur GitHub qui touche `Web/`, [un automatisme](../.github/workflows/page.yml) met la page publique à jour. Il n'y met ni les essais ni les outils.

## Refaire le monde

Si l'île change côté Unreal, relance l'export et range-le :

```bash
open ~/Applications/Massif.app --args -exporte=/tmp/massif
node Web/outils/alleger.mjs /tmp/massif
python3 Web/outils/images.py
```

Le premier script écrit `Web/monde/*.bin.gz` (221 Mo ramenés à 14) ; le second, les images `Web/monde/*.avif`, à partir de `Art/`. Il lui faut `avifenc`, numpy et Pillow.

Un seul fichier ne vient pas de là : `Web/monde/couleurs.bin.gz`. C'est une table qui donne, pour 33 × 33 × 33 lumières, la couleur que rend l'image du jeu Unreal avec les réglages de Massif. Elle ne dépend pas de l'île : il ne faut la refaire que si les couleurs du jeu changent. Le programme qui l'a calculée n'est pas publié ici, parce qu'il reprend des formules du moteur Unreal, dont le code n'est pas libre ; la table a été comparée à dix-sept images du jeu.

## Vérifier

| Commande | Ce qu'elle vérifie |
|---|---|
| `Web/essais/tout.sh /tmp/massif` | la logique, nombre à nombre, contre le C++ du jeu ; la netteté qui s'adapte, face à des cartes graphiques inventées ; un faux home trainer et un faux Zwift Click ; la mémoire des sorties |
| `Web/essais/pages.sh` | des séances entières jouées dans un Chrome invisible, sans carte graphique ; l'envoi vers un faux Strava ; la page publique, sans envoi direct ; l'onglet caché |
| `node Web/essais/vues.mjs images/` | les mêmes vues que `Scripts/vues.sh`, à comparer côte à côte |
| `node Web/essais/tour.mjs couts` | ce que coûte une image tout au long de la boucle |
| `node Web/essais/tour.mjs reel` | la cadence réelle pendant un tour complet, en onze minutes |
| `Web/essais/safari.swift` | une courte séance dans WebKit, le moteur de Safari ; la commande est en tête du fichier |

Les quatre dernières ont besoin du serveur, et d'une carte graphique libre.

## Comment c'est fait

| Fichiers | Rôle |
|---|---|
| `js/jeu.js` | l'ouverture, la boucle, le clavier |
| `js/ile.js`, `physique.js`, `cycliste.js` | la route, les watts, le vélo et les caméras |
| `js/boite.js`, `arret.js`, `ftms.js`, `pilote.js`, `bluetooth.js` | la boîte virtuelle, l'arrêt, la liaison avec le home trainer |
| `js/seance.js`, `garde.js`, `fin.js`, `strava.js` | le journal, sa mémoire, la fin de séance, l'envoi |
| `js/ecran.js`, `affiche.js`, `style.css` | l'affichage, l'affiche d'accueil, les pages |
| `js/monde.js`, `charge.js`, `paquet.js` | l'île exportée, remise en forme |
| `js/rendu/` | les matières, les ombres, la lumière, les photos, la netteté qui s'adapte |
| `outils/` | le petit serveur et ce qui allège l'export |

## Licences

Le code est sous [licence MIT](../LICENSE), comme le reste du dépôt. [Three.js](https://threejs.org) est sous [licence MIT](vendor/three-LICENSE.txt), la police Caprasimo sous [SIL Open Font License 1.1](polices/OFL.txt).

Massif n'est lié ni à Zwift ni à Strava. Zwift est une marque de Zwift, Inc. ; Strava est une marque de Strava, Inc.
