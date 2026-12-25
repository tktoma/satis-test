#pragma once

#include "CoreMinimal.h"
#include "Patching/NativeHookManager.h"

/**
 * Accès aux membres privés du jeu (2026-12-25). Le C++ ne vérifie pas les droits d'accès dans une instanciation explicite de modèle :
 * on y donne l'adresse du membre privé une seule fois, et une fonction amie la rend utilisable ailleurs.
 *
 *   struct FMonTag { using Type = void (AClasse::*)(int32); static void Before(TCallScope<void(*)(AClasse*, int32)>& Scope, AClasse* Self, int32 Value); };
 *   void PFInstallPrivateHook(FMonTag);
 *   template struct TPFPrivateHook<FMonTag, &AClasse::FonctionPrivee>;
 */
template <typename Tag, typename Tag::Type Member>
struct TPFPrivateHook
{
	friend void PFInstallPrivateHook(Tag)
	{
		using Invoker = HookInvoker<typename Tag::Type, Member>;
		Invoker::InstallHook(Tag::Name());
		Invoker::AddHandlerBefore(&Tag::Before);
	}
};

/** Pareil, pour lire une variable privée ou appeler une fonction privée : PFPrivateMember(FMonTag()). */
template <typename Tag, typename Tag::Type Member>
struct TPFPrivateMember
{
	friend typename Tag::Type PFPrivateMember(Tag) { return Member; }
};
