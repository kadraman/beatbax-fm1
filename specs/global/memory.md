# Memory contract

The FM-1 has **512 KB of on-chip SRAM** and **no external PSRAM/SDRAM**. Every feature that keeps
state in RAM — the song model, the composer, the renderer — draws from the same fixed capacity, so the
budget must be explicit and refusal loud. The full address map lives in [hardware.md](hardware.md); this
document covers allocation policy. The audio callback budget is a separate contract ([audio.md](audio.md)).

## MUST

- Treat the linker `RAM` region as the only **validated** general-purpose RAM; see
  [hardware.md](hardware.md) for the full map. Feature 010 extends this region from **96 KB to
  432 KB** (`0x01C08000..0x01C74000`, `.data` + `.bss`); the added span
  `0x01C20000..0x01C74000` is **pending hardware validation** (checklist-010).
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

## Measured baselines (feature 010)

| Item | Value | Source |
|------|-------|--------|
| `RAM` region (linker `.data`/`.bss`) | **432 KB** (was 96 KB; extension pending HW validation) | [hardware.md](hardware.md), feature 010 |
| `RAMTEXT` hot audio code | 24 KB | [hardware.md](hardware.md) |
| User stack / guards | 32 KB | [hardware.md](hardware.md) |
| Engine self-test pool (009) | 64 KiB | `specs/complete/009-device-song-engine/` |
| **Production engine pool (010)** | **224 KiB** | `firmware/app/{engine_selftest,composer_app}.c` |
| Engine stack depth (010) | 21,796 B of 24,320 B | `specs/complete/010-production-memory-budget/` |
| Host minimum model pools | 23–204 KB by fixture | `docs/engine.md` |

## Production budget

Feature 010 set the production on-device pool to **224 KiB** and extended the linker `RAM` region to
**432 KB** (see [`specs/complete/010-production-memory-budget/`](../complete/010-production-memory-budget/)).
The largest tracked fixture needs ~204 KB (host, after the `gb_ev_t` slimming), so 224 KiB fits it with
headroom. The added SRAM span `0x01C20000..0x01C74000` is hardware-validated
([`docs/hardware/checklist-010.md`](../../docs/hardware/checklist-010.md)); the measured device
high-water for the largest fixture is **196,808 B** of 229,368 B.

## References

- [hardware.md](hardware.md) — full SRAM/flash address map and control facts.
- [audio.md](audio.md) — callback budget and SRAM hot-path rules.
- [song-model.md](song-model.md) — shared model the pool backs.
- `specs/complete/010-production-memory-budget/` — the production budget decision.
