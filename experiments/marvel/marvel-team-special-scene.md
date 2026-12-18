# Marvel Team Special: native scene broadcast wiring

Source-only at TMNT main f9c48820a0e655d14800647e3165ed97195a81b6 and owned Marvel IL. No tests, compilation, build, asset work, rendering, or push.

**Registration:** in existing native Player link phase (source/player.c:8880–8887; normal caller source/game.c:5022–5031), after inherited/native links, register only actual Marvel Player actors for local symbolic message IDs TeamReady=85, TeamWaiting=86, TeamCancel=87, TeamExecuteRequest=88, TeamExecute=89. Exactly these are linked in retail Game.exe Player.AddMessageLinks @005f–0082. Native scene.h:23–39 names no ordinary native symbol with these IDs; native scene.c:447–462 indexes the byte range, appends and can fail allocation silently; retail MessageSystem.Link @0021–0033 also appends with no de-dup. Do not enroll a Player twice for the same bound scene/lifetime or imply a native profile's generic numeric messages are this typed protocol. If link enrollment was partial, do not enable, and reconcile only service-owned bindings without erasing unrelated messages.
 
**Call site and admission:** native source/player.c:8853–8876 is the existing object message entry. Add a profile-scoped identification/typed intake there and leave all existing cutscene, boss, attack, etc. filters and fallthrough unchanged. E.g. native MSG_ATTACK_RESULT has sender/victim same object/owner and live Breakable-dead checks @8856–8864; that is not a template for the 85–89 input rules. Native sceneBroadcast (source/scene.c:537–549) already flushes pending unlinks, traverses newest registration first, and invokes synchronously for non-disposed receiver with a vtable handler. Do **not** replace it with sceneSendTo: 531–535 checks initialized direct recipient but does not apply the broadcast linked policy.
 
**Extra retail receive checks:** ParisEngine MessageSystem.SendMessage @0042–0074 filters HasFocus, !GameObject2d.Disposed and virtual ShouldProcessMessage; GameObject2d.ShouldProcessMessage @0001–001d compares actual sender/receiver Scene when sender is a GameObject2d; there is no Player/Character override. Constructor and Init set focus true; LoseFocus/RegainFocus clear/set real field. Marvel Player.LoseFocus explicitly calls ParisObject.LoseFocus, then deactivates and calls Scene2d.RemovePlayer. Therefore use current receiver focus from actual owner/lifecycle, actual bound scene equality for GameObject senders and disposed guard. Don't substitute IsActive, Initialized as a broadcast filter, HasControl, onscreen, or scene player list membership for focus. 88 alone adds receiver active after broadcast admission. Native sceneLoseFocus/RegainFocus (120–143) call optional object hooks; native PlayerObjVT (8890–8897) has none. Marvel can bind focus on those real lifecycle hooks; merely attaching native Player does not prove its focus. Native sceneRemovePlayer (146–154) only removes from Scene.players, **does not unlink**. Native game room transition (source/game.c:6162–6181) can reinitialize the same Player address in a different Scene. On actual actor ownership teardown/room rebinding, invalidate old generation/focus and explicitly unlink old scene via existing rule before address reuse. This does not demand discarding a legit focused reserve just because active=false.
 
**Local carrier vs network:** retail MessageSystem.SendMessage @000c–00cd completes linked local fanout, then ContextManager/GameInfo/Achievement callbacks, then forwards only if send-over-network flag true AND connected. The examined current in-game Context/Stage/Scene, GameInfo and Achievement gameplay branches do not intercept IDs 85–89. Its second flag is reliable, verified by actual DelayedNetworkMessage.get_Reliable and PacketManager.Write dispatch. Connected coordinator rules in protocol are retained but transport remains unimplemented. The local C carrier below must only be installed on real **offline** Marvel scenes; it validates typed active-envelope identity before optional access so raw authored numeric values never become this protocol. Local 85/87/88/89 require actual same-scene Player sender at the owner hook. 86 uses a typed list and has no extra retail Player cast at its individual case; locally only the real coordinator emits it anyway. True remote reception needs existing packet owner APIs, real sender resolution/authority, typed framing and no rebroadcast of received event; don't serialize a void pointer or advertise System Link. A connected mode has to decline registration/emission of this local-only feature, not consume the action pretending it was delivered.
 
```c
/* Optional narrow private local envelope; embed in the Marvel scene profile, not
 * reusable Scene layout. Install only for selected Marvel profile with networking
 * actually disconnected. No extra linked listeners or queue. */
typedef struct MarvelTeamLocalDispatch {
    const struct MarvelTeamLocalDispatch *previous;
    Scene *scene;
    SceneObject *sender;
    int message;
    const MarvelTeamMsg *payload;
} MarvelTeamLocalDispatch;
typedef struct {
    const MarvelTeamLocalDispatch *current; /* initialized NULL, same-thread scene */
} MarvelTeamLocalBus;

static inline bool marvel_team_scene_message_id(int id)
{
    return id >= MARVEL_TS_READY && id <= MARVEL_TS_EXECUTE;
}
static inline void marvel_team_scene_emit_offline(MarvelTeamLocalBus *bus,
    Scene *s, SceneObject *sender, int id, const MarvelTeamMsg *payload)
{
    if (!bus || !s || !sender || !marvel_team_scene_message_id(id)) return;
    const MarvelTeamLocalDispatch frame = {bus->current, s, sender, id, payload};
    bus->current = &frame;
    sceneBroadcast(s, sender, id, &frame);
    bus->current = frame.previous;
}
/* Called only in actual Player.objMessage, before casting opaque legacy param.
 * Focus and scene inputs come from real actor ownership, not from active status. */
static inline const MarvelTeamLocalDispatch *marvel_team_scene_admit_offline(
    const MarvelTeamLocalBus *bus, Scene *message_scene, SceneObject *receiver,
    SceneObject *sender, const Scene *receiver_bound_scene,
    const Scene *sender_bound_scene, bool receiver_has_focus, int native_id,
    const void *legacy_param)
{
    if (!bus || !bus->current || legacy_param != bus->current ||
        !message_scene || !receiver || receiver->kind != OBJ_PLAYER ||
        receiver->disposed || !receiver_has_focus ||
        !sender || sender->kind != OBJ_PLAYER ||
        receiver_bound_scene != message_scene || sender_bound_scene != message_scene ||
        !marvel_team_scene_message_id(native_id))
        return NULL;
    const MarvelTeamLocalDispatch *f = bus->current;
    return f->scene == message_scene && f->sender == sender &&
           f->message == native_id ? f : NULL;
}
```

At admitted receive, resolve actual sender PlayerInfo/PlayerID and receiver owner/lists fresh, then invoke marvel_ts_handle_player_event with frame.payload. Not on admitted envelope → leave existing native processing unchanged (no downcast). The nested 85→86, 88→89, or solo 87 all run synchronous and restore the previous envelope at return. Do not retain these borrowed records for remote, queued, or future delivery. If source profile eventually admits another legitimate non-Player typed publisher of 86, that's a separate intake route, not blanket widening local send. This provider mapping adds no progress or gameplay logic. Private source header comments now use actual flag names, no extra Initialized gate.

Additional collision admission: the local envelope protects the new Player interception, but it does not stop a different ordinary/native listener on the same numeric Scene.links slot from seeing that opaque pointer. In the actual selected Marvel scene/link roster, reserve the five local slots for admitted team Player listeners and check for conflicting dynamic registrations before enabling; if one exists, supply a separate audited local slot mapping back to fixed retail 85–89 and use that mapping consistently at link, emit and receive. Connector code search found no matching named native uses but is not proof of every authored/dynamic subscriber. No unsafe fallback or cast of untrusted legacy param.
