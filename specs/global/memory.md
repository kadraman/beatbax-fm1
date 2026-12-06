# Memory contract

The FM-1 has **512 KB of on-chip SRAM** and **no external PSRAM/SDRAM**. Every feature that keeps
state in RAM — the song model, the composer, the renderer — draws from the same fixed capacity, so the
budget must be explicit and refusal loud. The full address map lives in [hardware.md](hardware.md); this
document covers allocation policy. The audio callback budget is a separate contract ([audio.md](audio.md)).

## MUST

- Treat the linker `RAM` region (**96 KB** at `0x01C08000`, `.data` + `.bss`) as the only
  **validated** general-purpose RAM; see [hardware.md](hardware.md) for the full map.
- Size every on-device memory pool as a **measured build-time constant** chosen from measured device
  high-water marks — never a guess.
- Refuse exhaustion with `BAX_ERR_OUT_OF_MEMORY` and a **named reason**; never silently simplify or
  drop song content to make it fit.
- Keep hot audio code in **SRAM** (`RAMTEXT`, 24 KB); never allocate from a general heap inside the
  audio callback.
- Treat the unvalidated span `0x01C20000..0x01C74000` (~336 KB) as **unusable** until a spec decision
  plus a hardware test validates it (feature 010).

## MUST NOT

- Assume SDRAM, PSRAM, or overlays exist on this part.
- Let `.data`/`.bss` exceed the 96 KB `RAM` region unless the extension has been hardware-validated.
- Soften validation so an over-budget song loads anyway.
- Double-count a shared buffer (interned/shrunk records, stacked pools) or leave live blocks behind on
  a refused parse.

## Measured baselines (provisional until feature 010)

| Item | Value | Source |
|------|-------|--------|
| `RAM` region (linker `.data`/`.bss`) | 96 KB | [hardware.md](hardware.md) |
| `RAMTEXT` hot audio code | 24 KB | [hardware.md](hardware.md) |
| User stack / guards | 32 KB | [hardware.md](hardware.md) |
| Engine self-test pool (009) | 64 KiB | `specs/complete/009-device-song-engine/` |
| Composer RAM fit (005) | 68 KiB pool, 5,124 B left | `docs/hardware/checklist-005.md` |
| Engine stack depth (009) | 21,764 B of 24,320 B | `specs/features/010-production-memory-budget/` |
| Host minimum model pools | 23–241 KB by fixture | `docs/engine.md` |

## Production budget

The production on-device pool size — large enough for the largest tracked fixture (241 KB host model)
within measured RAM — is decided and measured in **feature 010**
([`specs/features/010-production-memory-budget/`](../features/010-production-memory-budget/)). When 010
ships, record the measured device high-water mark and the pool constant here and update the table above.

## References

- [hardware.md](hardware.md) — full SRAM/flash address map and control facts.
- [audio.md](audio.md) — callback budget and SRAM hot-path rules.
- [song-model.md](song-model.md) — shared model the pool backs.
- `specs/features/010-production-memory-budget/` — the production budget decision.
