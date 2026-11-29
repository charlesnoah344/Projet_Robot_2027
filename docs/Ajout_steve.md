# Ajout du 29/11/2026 — cap voulu absolu dans `motion` (D025)

Résumé de ce qui a été ajouté au firmware du PAMI, pourquoi, et comment le tester.
Détails : décision **D025** (`docs/decisions.md`) et essai **T028** (`docs/journal-tests.md`).

> État : **code écrit et compilé, pas encore testé sur le vrai PAMI.**

---

## 1. Le problème : le carré se déforme un peu plus à chaque virage

Essai T028 avec le banc `test_trajectoire`, commande `c 500` (carré de 500 mm, en tournant à gauche).
Ce que donne le log de l'odométrie, PAMI arrêté :

| Virage | Cap avant | Cap après | Rotation réellement faite (voulu 90°) |
|---|---|---|---|
| 1 | 0,4° | 94,1° | 93,7° |
| 2 | 94,8° | 188,4° | 93,6° |
| 3 | 188,8° | 282,7° | 93,9° |
| 4 | 282,8° | 375,7° | 92,9° |

À l'arrivée, le cap est de 15,7° au lieu de 0°, et le PAMI croit être à 101 mm du départ.

Ce que ça montre :
- **chaque rotation dépasse d'environ 3,9°**. Le PAMI s'arrête près de la cible, puis glisse au
  freinage (déjà vu en T007) ;
- pendant les lignes droites, le régulateur d'angle tient son cap à 0,2° près. Il fonctionne bien ;
- l'odométrie **voit** l'erreur : ce n'est pas une roue qui glisse sans que les encodeurs le remarquent.

**Pourquoi l'erreur s'additionnait.** Avant, chaque mouvement oubliait les précédents :
- une rotation tournait de 90° **à partir de là où se trouvait le PAMI** ;
- une ligne droite gardait **le cap qu'elle avait à son départ**.

Personne ne rattrapait donc les 3,9° d'un virage, et le virage suivant en ajoutait 3,9° de plus :
4 × 3,9° ≈ 15,7°. Le régulateur d'angle tenait fidèlement un cap faux. Plus le PAMI roulait
avec ce cap faux, plus il s'écartait du carré prévu. C'est pour ça que l'erreur semblait « grandir ».

---

## 2. La solution : `motion` retient le cap que le PAMI DEVRAIT avoir

On ajoute dans `motion` une variable, le **cap voulu** (`targetHeadingDeg`), exprimée dans le repère
de l'odométrie : 0° = direction de départ, positif = vers la gauche.

| Fonction | Ce qu'elle fait avec le cap voulu |
|---|---|
| `turnAngle(a)` | Tourne de `a` depuis le cap **actuel** (comme avant). Ensuite : cap voulu = cap actuel + `a` |
| `turnToHeading(cap)` | **Nouvelle.** Tourne jusqu'au cap absolu `cap`, du côté le plus court |
| `driveDistance(d)` | Le régulateur d'angle compare le cap mesuré au **cap voulu**, et non plus au cap du début de la ligne |
| `resetPose()` | Cap voulu = 0° (direction de départ) |
| `stop()` | Cap voulu = cap actuel. Après une rotation coupée en route, la ligne suivante ne cherche pas à la finir |
| `targetHeading()` | **Nouvelle.** Renvoie le cap voulu (pour les logs et les bancs) |

**Effet concret.** Si un virage fait 93,7° au lieu de 90°, la ligne suivante commence avec 3,7°
d'erreur. Le régulateur d'angle les rattrape pendant les premiers centimètres : une petite courbe,
puis le PAMI est de nouveau dans l'axe voulu. L'erreur n'est plus reportée sur les virages suivants.

**Pourquoi on n'a pas modifié `turnAngle` pour corriger l'erreur directement.** La mission et le
contournement calculent déjà leurs angles à partir de la position mesurée (`decideNextMove`, dans
`logic/next_move.h`). Si `turnAngle` corrigeait aussi l'erreur, elle serait corrigée **deux fois**.

**Détail : `normalizeDeg`.** L'écart de cap est toujours ramené entre −180° et +180°. Sans ça,
179° et −179° sembleraient à 358° l'un de l'autre, alors qu'ils ne sont qu'à 2°.

---

## 3. Fichiers modifiés

| Fichier | Changement |
|---|---|
| `pami/src/motion.h` | Explication du cap voulu, `turnToHeading()`, `targetHeading()`. `HeadingDebug.headingDeg` = écart au cap voulu |
| `pami/src/motion.cpp` | Variable `targetHeadingDeg`. La ligne droite régule sur `normalizeDeg(cap odométrie − cap voulu)`. Mise à jour dans `turnAngle`, `stop`, `resetPose` |
| `pami/test_bench/trajectoire/main.cpp` | Le carré vise les caps absolus 90°, 180°, −90°, 0° avec `turnToHeading`. Nouvelle ligne à chaque fin de rotation : `[TRAJ] Fin de rotation : cap ..., voulu ..., ecart ...`. `r 360` garde `turnAngle` (un vrai tour complet) |
| `docs/decisions.md` | Décision D025 |
| `docs/journal-tests.md` | Essai T028 (le carré de 500 mm avant la correction) |

Compilation réussie : `esp32dev`, `test_trajectoire`, `test_parcours`, `test_odometrie`.
Les tests sur PC (`pio test -e native`) n'ont pas tourné : g++ n'est pas installé sur le PC.
Le dossier `logic/` n'a pas été modifié.

Les règles d'or ne changent pas : l'évitement reste actif, les commandes moteurs passent toujours
par `safety`, et il n'y a pas de `delay()`.

---

## 4. Comment le tester sur le vrai PAMI

1. Téléverser le banc, en donnant le port à la main. Le PAMI est sur **COM7** sur ce PC ; COM10 est un
   port Bluetooth sans ESP32 derrière :
   `pio run -e test_trajectoire -t upload --upload-port COM7`
   (ou sans câble : `pio run -e test_trajectoire_wifi -t upload`).
2. Lancer `c 500`, puis `c -500`, plusieurs fois chacun. Mesurer l'écart avec le départ (`m ...`).
3. **Si ça marche**, on doit voir :
   - à chaque fin de rotation, un écart d'environ +4° qui **ne grandit plus** (avant : 4, 8, 12, 16°) ;
   - au début de chaque ligne, un `u` non nul pendant environ 0,5 s : c'est le rattrapage ;
   - un carré beaucoup mieux refermé.
4. Normal : la dernière rotation n'a pas de ligne après elle pour rattraper son erreur. Il reste
   environ 4° à l'arrivée.
5. Noter le résultat dans `docs/journal-tests.md` (T029), puis passer D025 à « validée ».
6. Après les essais, **re-téléverser le firmware** : `pio run -t upload --upload-port COM7`.

---

## 5. Ce qui reste à faire

- **Réduire le dépassement des rotations** : il est maintenant rattrapé, mais pas supprimé. Pistes :
  arrêter la rotation environ 3,5° plus tôt pour anticiper la glissade, ou freiner plus doucement à la fin.
- **Vérifier la mission douve** (`go g` / `go d`) : elle profite aussi du cap voulu (virage puis ligne).
- **Limite à connaître** : tout se base sur les encodeurs. Si une roue glisse sur la table, l'odométrie
  ne le voit pas, et le cap voulu ne peut pas le corriger. Seul un gyroscope le pourrait (étape optionnelle).

