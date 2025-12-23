# Consistent Order Book Reconstruction (Stream Fragment)

This project implements `storage()` — a function that reconstructs a **consistent local view of an order book** from a **fragment** of events produced by a remote trading venue.

Because the venue is remote, events arrive delayed and the input may be missing earlier messages. Your goal is to process the fragment and either:

- output a single **latest, consistent order book snapshot** as a string, or
- output an **empty string** if a complete/consistent latest view cannot be determined or the input violates the rules.

---

## Event Stream Model

The input to `storage()` is one string containing multiple events separated by semicolons:

```
<Event1>;<Event2>;...;<EventN>
```

Each event is one of:

- **Snapshot** event: starts with `S`
- **Update** event: starts with `U`

### Timestamps

Immediately after `S` or `U` is a **non-negative integer timestamp** (remote exchange time) indicating when the event’s content was true at the venue.

**Monotonicity rule (per event type):**

- Snapshot timestamps must be strictly increasing among snapshots.
- Update timestamps must be strictly increasing among updates.
- Snapshots and updates may interleave, and cross-type timestamps may go backwards.

Valid examples:
- `U50;S45;U51`
- `S50;S52;U30;U31`

Invalid example:
- `S50;U49;S49` (snapshot timestamps decreased)

### Order Records (Data Items)

After the first comma (if present) is a comma-separated list of **order records**.

Each order record has the format:

```
<orderId><status><value>
```

Where:

- `orderId` is a non-negative integer unique identifier for an order
- `status` is a single uppercase letter (e.g., `A`, `B`, `C` — interpreted by the system as an order state code)
- `value` is a non-negative integer representing the order’s numeric attribute (e.g., size/quantity)

Examples of valid order records:
- `1A0`
- `23C15`

**Ordering rule inside an event:**

- If an event contains multiple order records, they must be listed in **strictly increasing `orderId`** order.
- Duplicate `orderId` within the same event is invalid.

Valid:
- `S60,1A1,2C2,3C1`
- `U46,1A2,3A3`

Invalid:
- `U46,2A4,1A3`

### Snapshot vs Update Semantics

- A **Snapshot** (`S`) represents the venue’s full order book state at that timestamp (all known orders).
- An **Update** (`U`) represents changes/additions for one or more orders at that timestamp.
- **Orders cannot be deleted** once introduced. The set of known `orderId`s can only stay the same or grow over time.

---

## Output

`storage(input)` returns a string which is a **snapshot at the latest timestamp observed in the fragment** (call it `T_latest`).

Output format:

```
S<T_latest>,<order1>,<order2>,...,<orderK>
```

Order records in the output must be sorted by increasing `orderId`.

Return an empty string if:

- any event/order record is malformed
- monotonicity rules are violated
- the fragment is internally inconsistent
- a complete, consistent order book at `T_latest` is **indeterminable** due to missing earlier context

---

## Consistency Expectations (What the Validator Enforces)

A fragment is considered consistent only if it is possible to maintain a coherent order book given:

1. **No-deletion:** once an order appears, later snapshots must still contain it.
2. **Snapshot coherence after updates:** consecutive snapshots after the first update (with no update between them) must be identical.
3. **Snapshot must reflect prior updates:** any snapshot must match the state obtained by applying all prior updates (up to that snapshot’s timestamp).

If these conditions fail, the function returns an empty string.

---

## Where to Look

- Implementation: `data_retrieval.cpp` (function `storage()`)
- Build system: `CMakeLists.txt`

---

## Build / Run (Windows + CMake)

If you want to build from the command line:

```
cmake -S . -B build
cmake --build build --config Debug
```

Run the produced executable from the build output directory (Visual Studio generators typically place it under a config folder like `Debug`).
