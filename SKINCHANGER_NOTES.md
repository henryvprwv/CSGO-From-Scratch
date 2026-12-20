# Skin changer: what's been verified in the running game (not yet written)

Read from the live csgo.exe with read-only memory probes. Addresses change each launch; the offsets don't.

## Item schema (skins dumped at runtime)
- `ItemSystem()`: in client.dll, the function that the pattern `E8 ? ? ? ? 0F B7 0F` calls.
  It starts with `A1 <global>`, and `*global` is the CEconItemSystem object.
- Maps are CUtlMap/CUtlRBTree laid out as
  `{ ?, pMemory, alloc, grow, root, count, firstFree, lastAlloc, pElements }`.
  Node links are 16 bytes, then the key, then the value.
- **Paint kits:** item system `+0x28C` (count `+0x2A0`, pElements `+0x2AC`). 1149 kits.
  - Node is 24 bytes: key int at `+16`, `CPaintKit*` at `+20`.
  - CPaintKit fields: `+0x00` id. `+0x04` name (CUtlString, char* first). `+0x14` description token. `+0x24` "_Tag" token (display name). `+0x78` rarity.
- **Alternate icons:** item system `+0x220` (count `+0x234`, pElements `+0x240`). 5141 entries.
  - Node is 120 bytes: uint64 key at `+16`.
  - `key = (defIndex << 16) + (paintKit << 2) + wear`. This says which finishes exist on which weapon or glove.
- **Item definitions:** item system `+0xF8` (1714 entries), node 24 bytes.
- **Localize:** `Localize_001` (localize.dll), vtable 11 = `Find(token) -> wchar_t*`.

## Forcing a refresh after changing skins
- ClientState: engine.dll pattern `A1 ? ? ? ? 33 D2 6A 00 6A 00 33 C9 89 B0` (unique). `**(pattern+1)`.
- Delta tick at `+0x174`. Confirmed: ForceFullUpdate does `cmp dword ptr [esi+174h], -1`. Set it to -1 to make the server resend everything.

## Netvars (dumper flattens nested tables)
- `CBaseAttributableItem->`: m_iItemDefinitionIndex, m_iItemIDHigh, m_iAccountID, m_iEntityQuality, m_szCustomName, m_nFallbackPaintKit, m_nFallbackSeed, m_flFallbackWear, m_nFallbackStatTrak, m_OriginalOwnerXuidLow
- `CBaseCombatCharacter->`: m_hMyWeapons (RecvPropArray3), m_hMyWearables
- `CBasePlayer->m_hViewModel[0]` (old-style RecvPropArray)
- `CBaseViewModel->`: m_hWeapon, m_hOwner, m_nSequence (hook its recv proxy for knife animations)
- `CBaseCombatWeapon->m_hWeaponWorldModel`

## Plan
- **Where to apply:** in `FRAME_NET_UPDATE_POSTDATAUPDATE_START` (stage 2). `C_BaseEntity::PostDataUpdate` then calls ValidateModelIndex, which re-reads m_nModelIndex.
- **Item fields:** m_iItemIDHigh = -1, fallback paint/wear/seed, m_iAccountID = xuid low.
- **Quality:** StatTrak 9, souvenir 12, knife 3.
- **Gloves:** create a CEconWearable with its client class CreateFn and put it in m_hMyWearables[0]. Release it when the player dies.
  - Unverified (needs an in-game probe): `SetModelIndex` vtable 75, networkable `PreDataUpdate` 6 / `Release` 1, entity `m_index` at `+0x64`.
  - client.dll pattern `55 8B EC 83 EC 10 53 56 57 8B F9 8B 0D` matches once (likely EquipWearable, unconfirmed).

## Stickers (written, not yet verified in game)
- Hooked: `IEconItemInterface::GetStickerAttributeBySlotIndexFloat` / `Int`, vtable 4 / 5 (econ_item_interface.h). Type 0 id, 1 wear, 2 scale, 3 rotation. `CEconItemView::GenerateStickerMaterials` reads them per slot.
- The item: `CBaseAttributableItem->m_Item` (embedded CEconItemView). IEconItemInterface's offset inside it is read from RTTI at runtime (console prints it).
- Sticker kits: `m_mapStickerKits`, expected at item system `+0x2B0` (right after the paint kits); scanned for if not. CStickerKit `+0` id, `+4` rarity, then 16-byte CUtlStrings (item name `#StickerKit_...`, inventory image `econ/stickers/...`).
