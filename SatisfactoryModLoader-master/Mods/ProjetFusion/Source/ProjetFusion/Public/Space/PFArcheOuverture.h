#pragma once

#include "CoreMinimal.h"
#include <initializer_list>

/**
 * Ouverture de la faille de la phase 6 (25/12, tktoma : « l'intro de notre trou de ver n'est pas assez naturelle, teste des trucs »).
 * Avant (style 0), une image complète était étirée : une fente, puis un zoom brusque, trois secondes après l'effet du jeu (191,8 s).
 * Maintenant le trou grandit depuis son centre (Ouvert, dans M_PFArcheFaille), en même temps que l'effet du jeu. tktoma a gardé le 3 (implosion), les autres restent à essayer avec /pf_arche faille.
 * Calcul pur (temps de Sequence_PA_Launch -> réglages) : le même fichier sert à l'aperçu hors du jeu.
 */
struct FPFArcheOuverture
{
	static constexpr int32 NbStyles = 4;
	static constexpr float Fin = 206.f;         // ensuite, plus aucune différence entre les styles

	float X = 1.f, Y = 1.f;                     // échelle de la faille
	float Ouvert = 1.f;                         // front qui s'ouvre depuis le centre : 0 fermé, 1 ouvert
	float Usure = 0.f;                          // bord rongé, 0 = net
	float Eclat = 1.f;                          // luminosité de la faille
	float Bord = 1.f;                           // cercle lumineux du bord
	float Tourne = 0.f;                         // rotation (radians)
	float Arcs = 0.4f;                          // part du temps où chaque arc électrique est visible
	float Boule = 0.f;                          // énergie des lasers au point de convergence (rayon)
	float Eclair = 0.f, EclairForce = 0.f;      // étoile de lumière (rayon, intensité)
	float Onde = 0.f, OndeForce = 0.f, OndeUsure = 0.f; // anneau qui se contracte vers le point (rayon, intensité, usure)
	float Lumiere = 1.f;                        // lumière sur l'Arche

	/** Rayon du front : le bord lumineux et les arcs le suivent. */
	float Front() const { return FMath::Clamp(1.5f * Ouvert - 0.13f, 0.02f, 1.f); }

	static FPFArcheOuverture Calcule(int32 Style, float T)
	{
		FPFArcheOuverture O;
		if (T < 0.f || T >= Fin) { return O; }
		O.Boule = Cles(T, { {179.f, 0.f}, {183.f, 18.f}, {189.f, 34.f} });
		O.Lumiere = Cles(T, { {179.f, 0.f}, {189.f, 0.4f}, {192.f, 1.4f}, {199.f, 1.f} });
		switch (Style)
		{
		case 0: // l'ancienne ouverture, pour comparer
			O.X = Cles(T, { {190.f, 0.002f}, {192.f, 0.03f}, {194.f, 0.06f}, {198.f, 0.85f}, {200.f, 1.f} });
			O.Y = Cles(T, { {190.f, 0.01f}, {192.f, 0.9f}, {194.f, 1.15f}, {198.f, 1.02f}, {200.f, 1.f} });
			if (T > 189.f) { O.Boule = Cles(T, { {189.f, 34.f}, {191.f, 60.f}, {193.5f, 0.f} }); }
			break;
		case 2: // déchirure : l'espace résiste, se fend, se referme deux fois, puis cède
		{
			const float Tremble = 1.f - Rampe(T, 196.5f, 200.f);
			O.X = Cles(T, { {190.7f, 0.004f}, {192.f, 0.05f}, {192.7f, 0.17f}, {193.4f, 0.07f}, {194.5f, 0.33f}, {195.2f, 0.18f}, {197.6f, 0.86f}, {199.4f, 1.05f}, {202.f, 1.f} })
				* (1.f + Tremble * (0.09f * FMath::Sin(T * 37.f) + 0.06f * FMath::Sin(T * 23.f)));
			O.Y = Cles(T, { {190.7f, 0.02f}, {192.f, 0.62f}, {192.7f, 0.80f}, {193.4f, 0.72f}, {194.5f, 1.f}, {195.2f, 0.92f}, {197.6f, 1.1f}, {202.f, 1.f} });
			O.Usure = 0.42f * (1.f - Doux(Rampe(T, 194.f, 200.5f)));
			O.Eclat = 1.f + 0.9f * Tremble;
			O.Bord = 1.f + 0.8f * Tremble;
			O.Arcs = 0.4f + 0.5f * Tremble;
			if (T > 189.f) { O.Boule = Cles(T, { {189.f, 34.f}, {190.8f, 46.f}, {192.8f, 26.f}, {195.5f, 0.f} }); }
			O.Eclair = 260.f;
			O.EclairForce = 2.2f * Cloche(T, 192.6f, 0.35f) + 3.f * Cloche(T, 194.4f, 0.4f) + 4.f * Cloche(T, 197.f, 0.8f);
			break;
		}
		case 3: // implosion : tout est aspiré vers un point, un silence, puis l'espace éclate et rebondit
		{
			const float U = FMath::Max(0.f, T - 191.6f);
			const float Taille = T < 191.6f ? 0.f : 1.f - FMath::Exp(-2.f * U) * FMath::Cos(3.6f * U);
			O.X = FMath::Max(0.002f, Taille);
			O.Y = O.X;
			O.Usure = 0.35f * FMath::Exp(-0.55f * U);
			O.Eclat = 1.f + 2.5f * FMath::Exp(-1.1f * U);
			O.Bord = 1.f + 1.5f * FMath::Exp(-1.1f * U);
			if (T > 189.f) { O.Boule = Cles(T, { {189.f, 34.f}, {190.2f, 40.f}, {191.1f, 5.f}, {191.6f, 3.f}, {191.9f, 0.f} }); }
			O.Eclair = Cles(T, { {191.5f, 40.f}, {192.1f, 480.f}, {196.f, 620.f} });
			O.EclairForce = T < 191.5f ? 0.f : 7.f * Rampe(T, 191.5f, 191.75f) * FMath::Exp(-1.1f * U) * (1.f - Rampe(T, 195.f, 196.f));
			if (T > 186.8f && T < 191.1f)
			{
				const float P = Rampe(T, 186.8f, 191.1f);
				O.Onde = FMath::Lerp(430.f, 8.f, FMath::Pow(P, 1.7f));
				O.OndeForce = 0.75f * Doux(P * 2.2f) * (1.f - Rampe(T, 190.8f, 191.1f));
				O.OndeUsure = 0.62f * (1.f - Doux(P * 1.25f));
			}
			if (T > 191.6f) { O.Lumiere = 1.f + 1.8f * FMath::Exp(-1.1f * U); }
			break;
		}
		case 4: // tourbillon : un vortex qui tourne vite et mal formé, puis ralentit et se stabilise
		{
			const float P = Rampe(T, 190.8f, 204.f);
			const float Reste = 1.f - P;
			O.Ouvert = 0.13f * Doux(Rampe(T, 190.8f, 192.6f)) + 0.87f * (0.6f * Doux(P) + 0.4f * (1.f - Reste * Reste));
			O.X = 1.f + 0.20f * Reste * FMath::Sin(T * 2.3f);
			O.Y = 1.f - 0.20f * Reste * FMath::Sin(T * 2.3f);
			O.Tourne = -13.f * Reste * Reste;
			O.Usure = 0.55f * (1.f - Doux(Rampe(T, 193.f, 203.5f)));
			O.Eclat = 1.f + 0.7f * Reste;
			O.Bord = 0.35f + 0.65f * Doux(P);
			if (T > 189.f) { O.Boule = Cles(T, { {189.f, 34.f}, {191.2f, 42.f}, {198.f, 0.f} }); }
			break;
		}
		default: // 1, naissance : une piqûre de lumière qui s'élargit en douceur depuis le centre, morceau par morceau (l'inverse de la fermeture)
		{
			const float P = Rampe(T, 190.9f, 204.f);
			const float Reste = 1.f - P;
			O.Ouvert = Doux(Rampe(T, 190.9f, 194.f)) * (1.f - Reste * Reste * Reste);
			O.X = 1.f + 0.02f * FMath::Sin(T * 2.1f) * Reste;
			O.Y = 1.f - 0.02f * FMath::Sin(T * 2.1f) * Reste;
			O.Tourne = -1.3f * Reste * Reste;
			O.Usure = 0.30f * (1.f - Doux(Rampe(T, 193.f, 202.f)));
			O.Eclat = 1.f + 1.2f * Reste * Reste;
			O.Bord = 0.6f + 0.4f * P + 0.8f * Reste * Reste;
			if (T > 189.f) { O.Boule = Cles(T, { {189.f, 34.f}, {191.4f, 50.f}, {193.5f, 34.f}, {197.5f, 0.f} }); }
			O.Eclair = 230.f;
			O.EclairForce = 2.f * Cloche(T, 191.5f, 0.9f);
			break;
		}
		}
		return O;
	}

private:
	static float Doux(float V) { V = FMath::Clamp(V, 0.f, 1.f); return V * V * (3.f - 2.f * V); }
	static float Rampe(float V, float A, float B) { return FMath::Clamp((V - A) / (B - A), 0.f, 1.f); }
	static float Cloche(float V, float Milieu, float Largeur) { const float D = (V - Milieu) / Largeur; return FMath::Exp(-D * D); }
	struct FCle { float Quand; float Valeur; };
	static float Cles(float V, std::initializer_list<FCle> Liste)
	{
		const FCle* Avant = nullptr;
		for (const FCle& Cle : Liste)
		{
			if (V <= Cle.Quand) { return Avant ? FMath::Lerp(Avant->Valeur, Cle.Valeur, Doux((V - Avant->Quand) / (Cle.Quand - Avant->Quand))) : Cle.Valeur; }
			Avant = &Cle;
		}
		return Avant ? Avant->Valeur : 0.f;
	}
};
