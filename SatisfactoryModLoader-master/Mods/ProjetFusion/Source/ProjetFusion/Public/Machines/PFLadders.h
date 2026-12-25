#pragma once

#include "CoreMinimal.h"

class AFGBuildableFactory;

/**
 * Échelles de nos machines (2026-12-25, tktoma : échelle du collecteur sans effet, montée qui fait avancer petit à petit).
 * Pendant la montée, le jeu pousse le joueur vers la paroi à chaque image. Ses propres machines ont donc une plaque de collision lisse
 * juste derrière les barreaux ; les nôtres n'en avaient pas, la paroi est 10 cm à 2 m plus loin. Appelé au BeginPlay de chaque machine.
 */
void PFSetupLadders(AFGBuildableFactory* Machine);
