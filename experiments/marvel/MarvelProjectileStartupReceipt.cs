using System;
using System.Collections.Generic;
using Paris.Engine;
using Paris.Engine.Graphics.Playfield;
using Paris.Engine.Scene;
using Paris.Game.Actor;
using Paris.Game.Attacks;

// Prep-only projection at supplied stock callbacks. Not wired to game startup.
// Receipts are host references, not native keys, IDs or durable records.
internal static class MarvelProjectileStartupReceipt
{
    internal enum Class { Unsupported, Shot, SpinAndShoot, Sentinel }

    internal sealed class Scope
    {
        // Distinct lease tokens issued by the real owners; retaining tokens
        // does not prove their liveness at later export.
        internal object ProductEpoch, AttackListEpoch;
        internal AttackList SelectedList;
    }

    internal sealed class Resolved
    {
        // The actual selected manager/result of the same successful load.
        internal Scope Scope;
        internal ParisContentManager Content;
        internal object SourceGeneration;
        internal GameObject2d Prototype;
    }

    internal sealed class MemberDraft
    {
        internal Resolved Source;
        internal Scope Scope;
        internal ProjectileAttackStats Attack;
        internal GameObjectPoolManager PoolManager;
        internal string PoolKey;
        internal GameObjectData Wrapper;
        internal Class Concrete;
    }

    internal struct Member
    {
        internal MemberDraft Draft;
        internal List<GameObjectData> ActualList;
        internal object MembershipEpoch;
        internal int Ordinal;
        internal GameObject2d InitializedActor;
    }

    internal static bool AcceptScope(
        object actualProductEpoch, object actualAttackListEpoch,
        AttackList returnedList, AttackList publishedList, out Scope result)
    {
        result = null;
        if (actualProductEpoch == null || actualAttackListEpoch == null ||
            returnedList == null || !ReferenceEquals(returnedList, publishedList))
            return false;
        result = new Scope { ProductEpoch = actualProductEpoch,
            AttackListEpoch = actualAttackListEpoch, SelectedList = publishedList };
        return true;
    }

    private static Class ExactClass(GameObject2d actor)
    {
        if (actor == null) return Class.Unsupported;
        Type actual = actor.GetType();
        if (actual == typeof(ShotProjectile)) return Class.Shot;
        if (actual == typeof(SpinAndShootProjectile)) return Class.SpinAndShoot;
        if (actual == typeof(SentinelHomingProjectile)) return Class.Sentinel;
        return Class.Unsupported;
    }

    // Called with original requests and exact returned effective source in
    // the ordinary GameObjectData setter before clone; not an independent load.
    // The caller already qualified the selected ordinary-cooked route and
    // authenticated Resolved.SourceGeneration from this actual return/cache.
    // Materialize immutable per-wrapper capture before taking the append lock.
    internal static bool TryRememberSelected(
        Scope scope, AttackList actualSelectedList, ProjectileAttackStats actualRequest,
        GameObjectPoolManager actualPoolManager, string actualKey, GameObjectData actualWrapper,
        GameObject2d setterReturned, Resolved selectedCookedSource, out MemberDraft result)
    {
        result = null;
        if (scope == null || scope.ProductEpoch == null || scope.AttackListEpoch == null ||
            actualSelectedList == null ||
            !ReferenceEquals(scope.SelectedList, actualSelectedList) ||
            actualRequest == null || actualPoolManager == null ||
            String.IsNullOrEmpty(actualKey) || actualWrapper == null ||
            selectedCookedSource == null || selectedCookedSource.Content == null ||
            selectedCookedSource.SourceGeneration == null || setterReturned == null ||
            !ReferenceEquals(scope, selectedCookedSource.Scope) ||
            !ReferenceEquals(setterReturned, selectedCookedSource.Prototype))
            return false;
        Class cls = ExactClass(setterReturned);
        if (cls == Class.Unsupported) return false;
        result = new MemberDraft {
            Source = selectedCookedSource, Scope = scope, Attack = actualRequest,
            PoolManager = actualPoolManager, PoolKey = actualKey,
            Wrapper = actualWrapper, Concrete = cls
        };
        return true;
    }

    // Immediately after the source list's actual Add and while its lock is
    // still held. Feed captured push operands and already observed actor;
    // no allocation, reflection scan, serialization or client callback here.
    // 'registeredList' is the verified same dictionary/key entry, not a
    // list reconstructed from _pools later. Epoch issued by that owner.
    internal static bool TryObserveAppend(
        MemberDraft draft, GameObjectPoolManager actualManager, string actualKey,
        GameObjectData appendedWrapper, GameObject2d initializedActor, Class initializedClass,
        List<GameObjectData> appendedList, List<GameObjectData> registeredList,
        object membershipEpoch, out Member result)
    {
        result = default(Member);
        if (draft == null || actualManager == null ||
            !ReferenceEquals(draft.PoolManager, actualManager) ||
            !String.Equals(actualKey, draft.PoolKey, StringComparison.Ordinal) ||
            appendedWrapper == null || !ReferenceEquals(draft.Wrapper, appendedWrapper) ||
            initializedActor == null || ReferenceEquals(initializedActor, draft.Source.Prototype) ||
            initializedClass != draft.Concrete || membershipEpoch == null ||
            appendedList == null || !ReferenceEquals(appendedList, registeredList) ||
            appendedList.Count == 0 ||
            !ReferenceEquals(appendedList[appendedList.Count - 1], appendedWrapper))
            return false;
        result = new Member { Draft = draft, ActualList = appendedList,
            MembershipEpoch = membershipEpoch, Ordinal = appendedList.Count - 1,
            InitializedActor = initializedActor };
        return true;
    }

    // Use only the actual bound backing field at an existing step use/store
    // edge. Setup's internal lookup can initialize/append *before* this store;
    // join by the real typed stats reference later, never by guessed GUID/name.
    internal static bool MatchesBoundStep(
        Member receipt, Scope scope, ProjectileAttackStep actualStep,
        ProjectileAttackStats actuallyBound)
    {
        return receipt.Draft != null && scope != null && actualStep != null &&
            actuallyBound != null && ReferenceEquals(receipt.Draft.Scope, scope) &&
            ReferenceEquals(receipt.Draft.Attack, actuallyBound);
    }
}
