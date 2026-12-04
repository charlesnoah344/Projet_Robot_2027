#include "mission.h"

#include <Arduino.h>

#include "config.h"
#include "console.h"
#include "logic/missions.h"
#include "logic/next_move.h"
#include "motion.h"

namespace mission {

namespace {

StartSide startSide = StartSide::LEFT;
const MissionStep* steps = nullptr;
uint8_t stepCount = 0;
uint8_t stepIndex = 0;
bool finished = true;
bool defendReached = false;

void logPose(const char* message) {
  if (!DEBUG_LOGS) {
    return;
  }
  const Pose pose = motion::pose();
  // Cap voulu (D025, D026) : l'écart avec le cap mesuré montre si la ligne vise bien le point.
  Console.printf("[MISS] %s | x = %.0f mm, y = %.0f mm, cap = %.1f deg (voulu %.1f deg)\n", message,
                 pose.xMm, pose.yMm, pose.headingDeg, motion::targetHeading());
}

void nextStep() {
  stepIndex++;
  logPose("Etape terminee");
  if (stepIndex >= stepCount) {
    finished = true;
    logPose("Mission terminee");
  }
}

}  // namespace

void start(StartSide side, MissionId id) {
  startSide = side;
  motion::resetPose();  // le PAMI est posé au point de départ : (0, 0), cap 0
  steps = missionSteps(id, stepCount);
  stepIndex = 0;
  finished = (stepCount == 0);
  defendReached = false;
  if (DEBUG_LOGS) {
    Console.printf("[MISS] Debut : %u etapes, depart a %s\n", stepCount, sideName(side));
  }
}

void update() {
  if (finished || defendReached) {
    return;
  }

  // Un mouvement est en cours : on le laisse finir. safety peut le suspendre (obstacle).
  if (!motion::isDone()) {
    return;
  }

  const MissionStep step = forSide(steps[stepIndex], startSide);
  if (step.type == StepType::DEFEND) {
    defendReached = true;
    logPose("Arrive : on reste ici, bras pret");
    return;
  }

  const MoveDecision next = decideNextMove(step, motion::pose());
  switch (next.action) {
    case MoveAction::DONE:
      nextStep();
      break;
    case MoveAction::TURN:
      if (DEBUG_LOGS) {
        Console.printf("[MISS] Tourner de %+.1f deg (vers %.1f deg)\n", next.value, next.headingDeg);
      }
      motion::turnAngle(next.value);
      break;
    case MoveAction::DRIVE:
      // La ligne vise le point (D026), pas seulement le dernier cap voulu : après un arrêt pour
      // obstacle ou un contournement, elle rattrape les quelques degrés d'écart en chemin.
      if (DEBUG_LOGS) {
        Console.printf("[MISS] Avancer de %.0f mm vers %.1f deg\n", next.value, next.headingDeg);
      }
      motion::driveOnHeading(next.value, next.headingDeg);
      break;
  }
}

bool isFinished() {
  return finished;
}

bool isDefendReached() {
  return defendReached;
}

}  // namespace mission
