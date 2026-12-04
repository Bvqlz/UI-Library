# Glossary

## Core terms

| Term | Meaning | Example |
| --- | --- | --- |
| Gesture | A hand action the core recognizes, reported by name with one of three outcomes, started, completed or cancelled. Modules never see gestures directly. | The user closes their hand, and the core reports `Fist` started, then `Fist` completed when they open it. |
| Intent | What the user means to do, independent of the gesture that expresses it. Modules bind to intents. Intents are Enhanced Input actions. | `Object.Grab` means "grab the thing I'm pointing at," whether that's done with a pinch or a fist. |
| Mapping | A data asset that says which gesture fires which intent. There is one mapping per study condition, and changing mapping needs no code change. | Mapping A binds `Object.Grab` to `Pinch`. Mapping B binds it to `Fist`. |
| Context | A group of bindings inside a mapping that is only active at certain times. When two active contexts use the same gesture, the higher priority one wins. | While navigating, the navigation context is active, so a pinch confirms a teleport instead of grabbing the chair under the ray. |
| Condition | One study setup, identified by the mapping it uses. It's chosen before a session and stays the same for every task in it. | The administrator starts a session with condition B, so every grab in that session is a fist. |
| Event | A message saying that something already happened. Modules broadcast events and react to other modules' events, and never call each other directly. | Object lifecycle broadcasts that the cart was removed, and manipulation deselects it if it was selected. |
| Event tag | The Gameplay Tag that names an event, written as `HTUI.Event.<Module>.<PastTenseVerb>`. Past tense because events report facts, not requests. | `HTUI.Event.Object.Removed` |
| Payload | The typed struct an event carries, holding the details listeners need. Payloads only gain fields over time, so existing listeners keep working. | The removed cart's payload holds its object ID, catalog ID and last position. |
| Event header | The shared struct at the start of every payload, holding the time, source module, hand and request ID. Any listener can read it the same way. | The header shows the cart was removed by the object lifecycle module, with the right hand, 42.3 seconds into the session. |
| Request ID | An ID in the event header that ties a request to every event it causes, so a whole attempt can be followed from start to end. | Adding the lamp produces a preview, a drag and a placement, and all three events share one request ID. |
| Listener | Code that has asked to receive a given event tag. Listeners run in the same frame the event is broadcast and never depend on each other's order. | Guidance listens for `HTUI.Event.Object.Removed` to finish its "remove an object" hint. |

## Module terms

These are defined in full in the module design docs. The summaries here show where they fit in the scenario.

### Object lifecycle (`HTUIObjects`)

Terms from the Object Lifecycle module. Full definitions are in `Design Doc Object Lifecycle.md`.

| Term | Meaning | Example |
| --- | --- | --- |
| Host | The application's implementation of the host interface. It supplies the catalog, checks whether a placement is allowed, and spawns, removes and restores objects. The library never decides these itself. | The room planner's host refuses to place the lamp inside a wall and gives the reason shown on the preview. |
| Host interface | The contract every host implements, `IHTUIObjectHost`: get the catalog, check a placement, spawn, remove and restore. It holds no logic, only the list of functions. | The sample app and the room planner each write their own host against the same interface, and the module works with both unchanged. |
| Object subsystem | The module's entry point, `UHTUIObjectSubsystem`, one per world. The host registers with it, and it reads the catalog, assigns object IDs and passes every check, spawn, removal and restore to the host. | The room planner's host registers when the level starts, and from then on every placement goes through the object subsystem. |
| Placement check | The host's answer to "can this object go here?": valid or not, plus a reason the user can read. Checking never changes the room, so it can run every frame while dragging. | Dragging the lamp into a wall returns "not valid: Overlaps the wall." and nothing is spawned. |
| Catalog entry | One item the user can add, with its catalog ID, display name, thumbnail and the actor to spawn. | The "Floor lamp" entry, with its picture and the lamp actor. |
| Catalog ID | The name of a catalog entry, shared by every object spawned from it. | Every lamp placed from the "Floor lamp" entry has the catalog ID `FloorLamp`. |
| Object ID | The unique ID of one placed object, assigned by the module when it's placed and stable for the session. Removal, undo and every event use it. | The user places two lamps. Both have the catalog ID `FloorLamp`, but each has its own object ID, so removing one never affects the other. |

### Manipulation

| Term | Meaning | Example |
| --- | --- | --- |
| Selected object | The one object currently being adjusted. Other modules learn about it from manipulation's Selected and Deselected events, and which module owns selection is still being confirmed. | The user selects the chair, and object lifecycle hears `HTUI.Event.Manipulation.Selected` and marks it as the current object. |
| Adjustment | One move, turn or resize that previews the change and only applies it if it ends in a valid spot. It can be cancelled or reset. | The user drags a table into a wall. It shows as invalid and returns to its start on release, and nothing is applied. |
| Coarse mode | The default way of adjusting, where the object follows the hand directly. | The user drags the chair across the room in one motion. |
| Precise mode | A slower way of adjusting, where hand motion moves the object less, in smaller steps, for exact placement. | The user switches to precise mode to line the chair up with a marker on the floor. |
| Dimension spec | What values a dimension of an object allows, with its unit, range and step. Sizes change through typed values checked against it, not by stretching. | The table's width allows 60 to 120 cm in 5 cm steps, so typing 130 is refused. |
| Room rules | The shared rules for whether a pose or size fits the room, such as the boundary and clearances. Proposed as a core type so object lifecycle and manipulation apply the same rules. | Moving the cart and placing a new lamp both refuse a spot closer than the required clearance to the wall. |

### Navigation

| Term | Meaning | Example |
| --- | --- | --- |
| Anchor | A viewpoint a developer places in a level, with a name, a position and a facing. Navigation finds anchors automatically. | The room planner places anchors at the door and beside the table. |
| Overview | The one anchor flagged as the view of the whole room, which the user can return to from anywhere. | The user jumps to the overview anchor in a high corner to see the full layout. |

### Guidance

| Term | Meaning | Example |
| --- | --- | --- |
| Hint | A short tip shown when the user starts a related activity or asks for help. Only one shows at a time, and others wait their turn. | The first time the user opens the catalog, a hint shows how to add an object. |
| Hint asset | A data asset describing one hint, with its trigger, success and cancel events, its text, and the intent whose gesture it demonstrates. Integrators add hints without code. | The "add an object" hint asset names the catalog opening as its trigger and a placement as its success. |
| Trigger event | The event that makes a hint appear. | `HTUI.Event.Object.CatalogOpened` triggers the "add an object" hint. |
| Success event | The event that counts as the user doing what the hint teaches. The hint ends after a set number of successes, two by default. | Each `HTUI.Event.Object.Placed` counts as one success, so the hint ends after the user places two objects. |
| Cancel event | An optional event that drops a waiting hint before it shows, so it never appears out of context. The hint can still appear later. | The user closes the catalog before the "add an object" hint gets its turn, so it's dropped and shows the next time they open the catalog. |
| Mapped gesture demo | The looping hand animation a hint plays, chosen from the gesture that fires the hint's intent under the active mapping. | The grab hint shows a pinch under mapping A and a fist under mapping B, from the same hint asset. |
| Hint dock | The consistent spot low in the user's view where hints appear. It follows the head with a slight delay and never blocks input. | The "add an object" hint appears in the dock while the user browses the catalog. |
| Help | The user's way of bringing back the hint for what they're doing now, even one that has already ended. | Mid-rotation, the user presses the help button on the wrist toolkit and the rotate hint plays again. |