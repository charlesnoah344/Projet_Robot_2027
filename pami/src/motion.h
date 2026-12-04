// Couche mouvement : transforme « avance de 300 mm » ou « tourne de 90° » en commandes de roues.
//
// Mesures par les encodeurs (D004) :
// - vitesse de chaque roue régulée (logic/speed_controller.h) ;
// - ligne droite : l'écart entre les distances des deux roues est corrigé en permanence ;
// - accélération et freinage progressifs (logic/speed_profile.h) ;
// - roue bloquée ou encodeur inversé : FAULT ;
// - position (x, y, cap) suivie en permanence par l'odométrie.
// Pas de marche arrière : on avance, ou on tourne sur place (safety refuse le reste).
#pragma once

#include <stdint.h>

#include "config.h"
#include "logic/odometry.h"
#include "logic/wheel_command.h"

namespace motion {

void begin();

// À appeler à chaque tour de loop(), avant safety. Recalcule les commandes toutes les 20 ms.
// commandBlocked : vrai si safety a bloqué la dernière commande (main.cpp passe
// safety::isBlocking()). motion ne dépend ainsi pas de safety, et le banc de test
// test_odometrie peut l'utiliser seul.
void update(uint32_t nowMs, bool commandBlocked);

// Cap voulu (D025) : motion retient le cap que le PAMI DEVRAIT avoir, dans le repère de l'odométrie.
// - une rotation le fixe ;
// - une ligne droite le tient : elle rattrape le dépassement de la rotation d'avant ;
// - resetPose() le remet à 0, stop() le met au cap actuel.

// Avance tout droit de distanceMm (> 0) en tenant le cap voulu. Remplace le mouvement en cours.
// speedMmS : vitesse de croisière (DRIVE_SPEED_MM_S par défaut).
void driveDistance(float distanceMm, float speedMmS = DRIVE_SPEED_MM_S);

// Avance de distanceMm en tenant le cap headingDeg (repère de l'odométrie), qui devient le cap voulu.
// Pour la mission (D026) : quand le PAMI est presque dans l'axe d'un point (moins de
// HEADING_TOLERANCE_DEG), il avance sans tourner, et la ligne rattrape le petit écart en chemin.
void driveOnHeading(float distanceMm, float headingDeg, float speedMmS = DRIVE_SPEED_MM_S);

// Tourne sur place de angleDeg, compté depuis le cap ACTUEL. Positif = vers la gauche (sens inverse
// des aiguilles d'une montre). Cap voulu ensuite : cap actuel + angleDeg.
void turnAngle(float angleDeg);

// Tourne sur place jusqu'au cap headingDeg (repère de l'odométrie), du côté le plus court.
// Pour enchaîner des virages sans que leurs erreurs s'additionnent (carré : 90, 180, -90, 0).
void turnToHeading(float headingDeg);

// Cap voulu actuel, en degrés (entre -180 et +180).
float targetHeading();

// Arrête tout mouvement (freinage).
void stop();

// Vrai quand le dernier mouvement demandé est terminé (ou qu'il n'y en a pas).
// « Terminé » = cible atteinte ET PAMI vraiment arrêté (D024) : le mouvement suivant démarre à l'arrêt.
// Après stop(), c'est vrai tout de suite.
bool isDone();

// Vrai pendant une ligne droite (pas pendant une rotation sur place).
// Un obstacle ne compte que si le PAMI avance vers lui.
bool isDriving();

// Vrai si une roue est bloquée ou tourne à l'envers. Le reste jusqu'au redémarrage.
bool isFaulty();

// Position et cap mesurés par les encodeurs (logic/odometry.h).
Pose pose();

// Remet la position à (0, 0), cap 0 : le point de départ de la mission.
// Sans ça, les déplacements à la main pendant la mise en place fausseraient la position.
void resetPose();

// Commande demandée pour les roues. Elle passe ensuite par safety, qui a le dernier mot.
WheelCommand command();

// Ce que le régulateur d'angle (logic/heading_controller.h) a calculé au dernier cycle d'une ligne
// droite. Lecture seule, pour le banc test_trajectoire : le match ne s'en sert pas.
struct HeadingDebug {
  uint32_t cycle = 0;          // augmente de 1 à chaque cycle de ligne droite : repère un nouveau calcul
  float headingDeg = 0.0f;     // écart entre le cap mesuré et le cap voulu (+ = trop à gauche)
  float correctionMmS = 0.0f;  // u_θ : ajouté à la roue droite, retiré à la gauche
  float integralMmS = 0.0f;    // part intégrale de u_θ
  float leftTargetMmS = 0.0f;  // consignes envoyées aux régulateurs de vitesse
  float rightTargetMmS = 0.0f;
};
HeadingDebug headingDebug();

}  // namespace motion
