# Handoff: Virtua Tennis 3 port (2026-11-02)

The PC release (NoCD 1.0.1 build) is statically recompiled to C and runs natively on macOS and on
Android (Retroid Pocket, Snapdragon 8 Gen 2). Mac and Android now share one renderer, Vulkan
(`runtime/src/render/vk.c`, MoltenVK on the Mac), so a fix in it reaches both. Game data stays in
`../dump` and is never committed.

## Where things stand

- **Mac:** Vulkan is the default. `VT3_RENDERER=gl` forces OpenGL (`gl33.c`, still the reference);
  with the variable unset the game falls back to OpenGL when no Vulkan instance can be made.
- **Android:** Vulkan only. Player models, clothes and sideline figures now render correctly on the
  Retroid (confirmed by the owner). The Retroid's primary use is the goal; keep it asleep when idle.
- Menus, tournament flow, serving, rallies, scoring all work on both. Mac audio is clean.
- Court shadows are fixed on both backends (below). The .app now bundles the Vulkan loader.

## Review rounds (2026-11-02, all on `main`)

Code review of the runtime, shim and translator, then fixes. Each row's commit message has the
detail and the verification.

| Commit | Change |
|---|---|
| 2f95b29, de2d68d | **D3D9 safety.** Constant copy no longer over-reads (224 PS regs), Set/Get shader constant range checks cannot wrap, off-centre RH projection signs, NULL checks on stub objects, 64-bit level sizes, shader release drops its program cache entries. Draws whose vertex or index range overruns the buffer (e.g. a negative BaseVertexIndex) warn once and return INVALIDCALL. |
| 710c0fd | **Vulkan sync and limits.** Barriers between the swapchain clear and the letterbox blit and for blits into a TRANSFER_DST image; UBO descriptors use `UBO_SLOT` instead of `VK_WHOLE_SIZE` (maxUniformBufferRange); relative constant reads outside c0..c255 return 0 as in D3D9; `VK_ERROR_SURFACE_LOST_KHR` rebuilds the surface next frame (Android); cube views for s8..s15. |
| 19669ed | **Upload WAR barrier, alpha clamp.** A texture re-upload now waits for in-flight sampling/blits (it could tear a texture for a frame). The alpha test compares the alpha clamped to [0,1], as D3D does. Translator change: the pack was regenerated; the old one is `../dump/android/shaders.pack.pre-710c0fd`. |
| 49dafdb, 12e46b6 | **Android backgrounding.** With no window the pump blocks in `ALooper_pollOnce(-1)` with AAudio paused: 39 CPU ticks over 20 s backgrounded on the Retroid, against a full core before. Resume rebuilds the swapchain. No audio resume while the activity is being destroyed. Also: hat axes no longer release a d-pad held by key events, installer reads capped and writes fsynced, ISO directory records bounds-checked, SDL pads not opened twice. |
| 49dafdb | **AAudio disconnect recovery.** The error callback flags the stream and the pump reopens it on the game thread, keeping the ring. **Needs a Bluetooth connect/disconnect test on the device.** |
| ddfafca, 12e46b6 | **kernel32 threading.** CloseHandle on an event/mutex defers the free to the last waiter; PulseEvent on auto-reset releases one waiter per pulse (pulses counted, capped by waiters); timed GIL waits keep one deadline slot each (32); the safepoint ticker sleeps out its period instead of waking every 1 ms; HeapCreate takes its region from the VM allocator (no overlap with VirtualAlloc/stacks). |
| ddfafca | **rt.** `vt_fst64_rc` stores the double unchanged (RC was rounding it to an integer under truncate/floor/ceil); `vt_pmaddwd` without signed overflow; 16-bit idiv traps INT32_MIN/-1; `build_native.py` object reuse check was inverted. |
| 12ecbd1, 37ee1c9, 205ca38, f9881b4 | **Recompiler emitter.** XMM pxor/por/pand/pandn, padd/psub, pcmpeq inline; rep stosb/stosd/movsb bulk paths (memset/memmove with overlap and pattern guards); `pause` is a nop; x87 stack top and control word held in locals (1930 functions). Each checked by a differential harness of old vs new emitter output on random states (0 mismatches, mutants caught); 44/44 recomp tests pass. |
| c69f7ca | **Native CRI reverb `fn_006afd00`** (see Performance below): 8.8x in a microbenchmark, check mode 300/300 on the current build. `../dump/recomp/mainc/vt3.c` and `../dump/recomp/vt3_nocd/vt3.c` were re-translated for it; the old copies are `vt3.c.pre-2026-11-02` next to them. |
| c25f21d | **dsound, dinput, user32.** DI keyboard queue cleared on Acquire/SetProperty, overflow drops the oldest and reports DI_BUFFEROVERFLOW; dsound Duplicate copies fresh-block flags, Unlock marks at the given pointers, GetStatus/GetCurrentPosition/Lock read play state under `g_mu`, a finished one-shot reports stopped; MessageBoxA returns IDYES/IDOK etc. by button set; wsprintfA `%ls`/`%S` read UTF-16. |
| eabcbc7 .. 487662f | **Recompiler correctness.** Scalar SSE memory operands read 4/8 bytes, not 16; shld/shrd set OF; ldmxcsr/stmxcsr round-trip a stored MXCSR (rounding/FTZ not honoured); f2xm1 via `expm1`; prefetcht2/prefetchw nops. **Flags now flow across jump/fallthrough edges into other function entries** (`vt3_cpu.eflags`, `VT_SPILL_FLAGS`): a liveness scan found one live game bug, the `jbe` at the entry 0x455645 (reached by fallthrough after a `comiss` at 0x455612) never branched, so its clamp store always ran. 46/46 recomp tests. |
| 47a6cc3 | **Flags back through `ret`** where a caller reads them: one site in VT3.exe, the CRT x87 helper 0x65cb65 returns status in ZF and the `je` after the call at 0x6542c7 never branched. 3 generated lines change; t24_flagret; 48/48 tests. `vt3_cpu` grew (mxcsr, eflags appended): vt3.o must be rebuilt from the current header, and the reference `vt3.c` in `mainc`/`vt3_nocd` was re-translated again. Not tested on the Retroid (it disconnected); Mac match clean. |
| 80098c2 | **Build tooling.** `gen_spirv_pack.py --bins` writes rebuilt shaders to a temp dir (not `../dump`) and fails over PACK_MAX (2048); `build.py` checks tools before the long steps and marks the disc unpack done only on success; `recomp.py` rewrites `vt3.c` only when it changed; CMake finds Python3; `build_apk.py` warns on a new signing key (`*.keystore`, `*.jks` ignored). |
| 34f5802 | **GL black screen.** `gl_tex_upload` called `glGenerateMipmap` before raising `GL_TEXTURE_MAX_LEVEL`, so mipmapped textures were incomplete and sampled black. GL now renders menus and matches. The distorted players seen then were not GL: see 3328677 |
| ec3fe83 | **Android installer.** One install at a time (Back and a relaunch or recreate mid-install no longer start a second extraction into the same tree); `install.ok` needs `data2/Resource`, so another game's InstallShield disc isn't marked installed; `keyboard|navigation|uiMode|...` configChanges so connecting a pad no longer recreates the NativeActivity and ends the match. **Needs a device test:** pad hotplug mid-match, Back/rotate mid-install |
| 355bfd9 | **Touch hover, standalone pads.** Android hover/scroll/outside motion events no longer press an on-screen control (a hovering Bluetooth mouse or stylus could hold a button, since no UP follows); the standalone runtime inits input before the platform opens pads. Audio ring, backends, ADX, mixer edges, hotplug and key queue reviewed clean. **Needs a device test:** mouse hover over the touch buttons |
| 9fd8447 | **LockRect rect, surface owner refs.** Texture/cube/surface LockRect return the rect's top-left (DXT: its block) instead of the level start, and reject a rect outside the level; a surface from GetSurfaceLevel/GetCubeMapSurface holds a reference on its texture (it points into the texture's storage). Selftest checks for both and for LookAtRH/OrthoOffCenterLH/Vec3Project/PlaneFromPoints. Open: SetRenderTarget/SetDepthStencilSurface hold no reference; scalar `float a[N]` in SetFloatArray packs 4 per register |
| 47082b8 | **Save path, Win32 conventions.** WriteFile honours its OVERLAPPED (the save writer at 0x4288ff writes at its offset and reads the count back through GetOverlappedResult; the stale count could fail a save); SetEndOfFile, DeleteFileA and MoveFileExA added (the save code imports them; reaching one exited with "unimplemented import"); SetFilePointer negative seek error; GetModuleFileNameA truncation; WideChar/MultiByte short buffers; CompareStringW -1 bounds. Selftest runs the save sequence. **Needs a play-through save on Mac and device** |
| afac9c1 | **Bound targets hold references.** SetRenderTarget/SetDepthStencilSurface AddRef the new surface and release the old (`d3d9_hold`); Reset rebinds the back buffer and implicit depth; the device keeps its own reference on both. Measured: one game path does GetSurfaceLevel, SetRenderTarget, Release, which freed the bound RT0 about 8000 times in a 60 s match, so `d3d9_target_missing` saw no surface and treated it as the back buffer |
| 448a6f3 | **Save path verified on Mac.** Create Save on first boot, autosave on leaving Options, checksum Load Error on a damaged file and Delete from it (DeleteFileA from 0x4284cf), and a changed setting surviving a reboot all work. The save is one synchronous 442368-byte WriteFile; SetEndOfFile/MoveFileExA are only in the CRI file layer (0x42f630, 0x42f6b0) and were not reached. Adds `VT3_TRACE_IMPORTS="CreateFileA,WriteFile"` to log named imports with caller and EAX. Scripts: plain `N:KEY` steps are absolute times, use `wN:KEY` for menus |
| 3328677 | **Giant distorted players (regression from 02d79b4).** Since 02d79b4 a function starts from `c->eflags`, which only tail jumps and fallthroughs write, so a function entered by a normal call that reads a flag first saw a stale value. CRT acos calls 0x65cba8 (ZF = Inf/NaN) and then 0x654e98, whose first flag use is a `je` on that ZF; a stale ZF=1 sent ordinary arguments down the special-value path and broke bone rotations (huge stretched player with a matching shadow, GL and Vulkan alike, most runs). A direct call into a flag-reading entry now counts as a flag reader (the helper hands its flags back through `ret`) and spills the caller's flags. Four lines of vt3.c change; t25_flagcall matches Wine; bisected with a skinned-extent detector (0 bad draws before 02d79b4 and after this fix, 300+ between). `../dump/recomp/mainc/vt3.c` and `vt3_nocd/vt3.c` re-translated (backups `.pre-52ae31a`). Not handled: ~80 entries that read flags only through `shl reg, cl` and are never called directly |

**Check mode** (`VT3_NATIVE=check`) is now per function (own count, mode, timing), follows each
call's esp, and holds safepoints off during a check. `VT3_SAFEPOINT_MS=0` now stalls loading, so do
not combine it. The reverb's checks run from boot on the audio thread and stall start-up about a
minute: check cloth in a separate run (the commit message of c69f7ca has the details).

**Measuring on the Retroid.** CPU ticks over a match window cannot resolve changes under about 5%:
CPU frequency scaling, and scene variance from the random venues (`instructions:u` ranged 121-152 G
per 40 s). `simpleperf stat --app net.vt3port.game -e cpu-cycles:u,instructions:u` works from
`adb shell`; kernel events and `-p` are refused. A profile at 60 fps put the game thread at ~0.59 of
a core and the CRI audio thread at ~0.15, the latter constant regardless of frame rate.

**Not merged / open:**
- Native CRI resampler `fn_006b29f0`: on branch `worktree-agent-a9f364718d16767b2` (`dc37542`),
  bit-identical, but worth only ~0.15% of a core; left out for risk against benefit.
- `texkill` tests xyz, not w; left as is (the MS docs say xyz).
- Mixer clock drift against the device clock: needs ear testing.
- One Vulkan memory allocation per texture: fine on Adreno so far.
- A texture re-uploaded twice in one frame: ordering of the draws between is latent, not seen.

## Performance and audio (session of 2026-10-24)

Retroid, Exhibition match, 60 s windows, rotated runs (a single window swings about 5 fps with the
venue and opponent, so compare rotated runs or env switches in one APK, never single runs). Run
with `/tmp/vt3run.sh NAME SECS ENVFILE` and `python3 /tmp/vt3an.py LOG` (kept outside the repo).

- Now: **88-98 fps median with safepoints off, 73-93 with the default 8 ms safepoints**; GPU 4-5.6 ms
  a frame, so the limit is CPU. Before this session: 75-80 fps.
- Also landed later: constant block tails no longer zeroed and identical blocks reused within a frame
  (`71072cf`, `VT3_UBO_DEDUP=0` off), D3D9 object lookup inlined (`a591585`).
- Landed: SSE registers in locals (`ae97d87`), toward-zero float stores inline (`450c695`),
  zero-copy vertex ring (`90f9c69`), getenv off the per-draw path, guest load/store helpers inline,
  API 29 build, the nested-call stack word in the TEB instead of TLS, directed lock handoff on by
  default, loop safepoints (re-translate vt3.c to get `VT_SAFEPOINT`).
- Measured and dropped (do not retry as is): vectorised index rebasing (faster in the profile,
  slower on the device: the Vulkan ring is uncached and the next draw's recording got slower),
  static vertex buffers on the GPU (`exp/vb-cache`), the DirectSound cursor hold (`exp/ds-hold`),
  safepoints gated on missing Presents, converting indices in cached scratch and copying them into the
  ring in one memcpy (same fps as the direct 2-byte stores: 82.5/83.3/94.0 against 81.3/82.8/94.1).
- Profile now (simpleperf, `ANDROID_SERIAL=c27c2f60`: a TV is also on adb): `fn_00421e90` (cloth
  solver) 12%, memcpy 9% (half the game's own copies, a quarter each d3d9_draw and the Vulkan draw),
  d3d9_draw 6%, vt_icall 3%, syscall/futex 4%.
- Android `vt3.c` now compiles at `-O2 -g0` (`83b3972`): faster to build, less memory, 2-4 fps faster.
- Profile-guided build, opt-in (about 2.5% more): `cmake ... -DVT3_PGO=gen`, install, play a match for
  a minute, `adb pull /sdcard/Android/data/net.vt3port.game/files/vt3.profraw`, then
  `$NDK/toolchains/llvm/prebuilt/darwin-x86_64/bin/llvm-profdata merge -o vt3.profdata vt3.profraw` and
  rebuild with `-DVT3_PGO=$PWD/vt3.profdata`. The profile holds the translated game's function names and
  counts, so keep it out of the repo.
- **Native cloth solver** (`tools/recomp/rt/vt3native.c`, on by default, `VT3_NATIVE=0` turns it off): a hand-written
  `fn_00421e90`, bit-identical to the translation on 1,400 checked calls (`VT3_NATIVE=check`, Mac).
  Retroid: the solver drops from 18.6% to 7.7% of samples; rotated runs 91.2 against 86.7 fps over 5
  pairs (a wash over 3 earlier ones). Add more functions with recomp.py `NATIVE_OVERRIDES`.
- **Native audio reverb** (same file and switch): `fn_006afd00`, the CRI reverb run once per sample on the
  audio thread (pre-delay, five allpasses, nine comb filters = `fn_006afc80` inlined). It keeps the
  translation's double arithmetic and truncating float stores (cw `0x0C3F`) and drops the per-`fadd`
  `vt_fbadcw` call: 500/500 checked calls bit-identical (Mac), 8.8x faster in a 4M-call microbenchmark
  (640 to 73 ns a call). Needs a re-translation (`NATIVE_OVERRIDES` gained `0x6afd00`).
- **Audio:** the remaining dropouts happen between ordinary frames: the audio writer gets the lock
  about once a frame. Safepoints trade about 10% of match frame rate for about 4x less gated
  silence. The owner decides by ear (`VT3_SAFEPOINT_MS=0` in vt3.env turns them off).

## Performance (session of 2026-10-18)

In-match frame rate, averaged over a full rally. The Mac figures come from one fixed scripted match
and compare directly against each other; the Retroid's do not, for the reason under the table:

| | Mac | Retroid |
|---|---|---|
| before | 79.3 fps (12.60 ms) | 35 fps |
| after | 102.3 fps (9.78 ms) | 49.6-62.9 fps depending on the match |

The Mac figures are from one fixed scripted match and compare directly. The Retroid's do not: each
launch draws a new opponent and venue and the work varies with them, so the two numbers bracket it
rather than trend it.

Everything is host CPU; the GPU is ~3.5 ms a frame on the Retroid, so it is nowhere near the limit.
Five things got it there, all on `main`:

- **`9e95268`** the guest's x87 work runs in the host double unit instead of the bit-by-bit soft
  float, guarded so it only fires for the control word this game runs in. ~1.2x on its own.
- **`839f335`** the x87 *register file* is held as host doubles, so the guard and the conversion at
  both ends of every operation go too and an add is an add. `vt_x80` is now a typedef for `double`,
  which is what lets the translated code stand unchanged - it declares `vt_x80 t = vt_fld32(...)` at
  ~22,000 sites and never touches a field. Mac, uncapped: 117.1 fps against 102.3.
- **`1ffabb4`** typed stores instead of `memcpy` in `wr16/32/64`, so the guest memory base is not
  reloaded after every store.
- **`4669aea`** a direct-mapped cache for `vt_icall` (which binary searched 572 import addresses on
  every host call, 9.6% of CPU) and the per-draw constant copies: the shim copied the device's 4 KB
  vertex and pixel arrays, the renderer copied them again, on top of clearing whole uniform blocks.
  The device arrays now go straight through.
- **`909f94f`** `0.0` used to fail the fast-path guard and fall into the soft path, which is most of
  why `pack_round` was 4.7% of CPU.

**`build_native.py` keys the translated object's cache on the runtime headers as well as `vt3.c`.**
The translated code includes `vt3rt.h` and declares `vt3_cpu`, so an object built against an older
copy of the header links happily and is then wrong at run time - the struct's layout had changed
under it. The check used to compare mtimes against `vt3.c` alone.

**The double register file has no precision control.** `vt_fadd` warns once if it ever sees a
control word other than 0x037F, and a full match run produces exactly one such warning: 0x0C3F,
single precision toward zero, from a library `control87` path. There is no constant 0xC3F in the
translated code and only four FPU env save/restore sites in the whole game, so it is not game math.
The rounding mode is still honoured by every store and integer conversion.

**Measurements on the Retroid must be checked against a screenshot.** Navigating with
`keyevent 54` (Z) after a match ends walks the menus instead of keeping a rally going, and a menu
runs at ~118 fps. Capture a frame at the start and the end of the window and confirm both show the
match, or the number means nothing.

`VT3_FPS_CAP` defaults to the display's rate: 60 on the Mac, 120 on the Retroid. The Mac's pacing is
free at 60. On the Retroid, holding the game to 60 would show each frame twice over while the frame
times still land unevenly - judder. At 120 the budget is 8.3 ms, below what a frame costs today, so
nothing sleeps and the game runs flat out, and if it ever reaches 120 the same code holds it there.
`VT3_FPS_CAP=0` still turns the limit off entirely.

**In-match rates only compare within one run.** Every launch picks a different opponent and venue,
and the load varies with them - measured uncapped, one match ran at 62.9 fps and another at 49.6.
Screenshots were taken at both ends of every window below, because Z walks the menus once a match
ends and a menu runs at ~118 fps. Do not attribute a difference between two runs to a change you
made until you have seen the same scene.

Running at a true, steady 120 would need roughly 1.9x more, and the two things that could supply
it are the x87 register file being held as host doubles rather than x80 (x87 is 27% of CPU;
generated code touches the register file only through `FPUSH`/`FPOP`/`FST`, so it needs no
recompilation of `vt3.c`), and `rep movs` translating to `memmove` instead of a dword loop
(`fn_00421e90` is 20.7%, and its 64-byte struct copies are scalar).

## Fixed this session (all on `main`)

| Commit | Fix |
|---|---|
| *this session* | **Menu sound: the mixer's gargle and clicks.** The per-buffer mix is rewritten as `ds_mix_render` (declared in `win32/dsound.h`, checked by the new `test_dsound_mixer` in `tests/selftest.c`). (1) Q32 phase stepping with **linear interpolation** replaces nearest-sample conversion: a 22.05/44.1 kHz buffer (the menu SFX) is resampled smoothly instead of sample-held, which aliases into the hard, gargly edge, while 48 kHz (the streamed music) passes through bit-exact because the phase fraction is always zero. (2) The stale-block policy from e8d1a37 cut to silence the instant the mixer stepped into a block the game had not rewritten, and every miss was a click; the block now drives a Q15 **gate that ramps over 2 ms** (`VT3_MIX_RAMP_FRAMES`) out and back in, and `Play`/`SetCurrentPosition` start with the gate closed, so a sound fades in instead of clicking mid-waveform. Old audio is still never replayed. (3) **`SetFrequency` and `SetPan` were accepted and then ignored**: `b->freq` now drives the playback rate and both cursors, and pan attenuates the far channel linearly. Also: the setters take `g_mu` (the mixer could read a half-written WAVEFORMATEX), `GetCurrentPosition` takes one clock read for both cursors, the fresh-block bookkeeping carries `last_blk` in the buffer instead of restarting at every 4 ms chunk (the block at each chunk boundary kept its mark for ever and could replay at a loop wrap), and `DuplicateSoundBuffer` copies volume/pan/frequency. Bench (x86 VM, worst case): 240x realtime mixing 32 concurrent 22.05->48 kHz buffers, ~87 ns an output frame. **Needs a listen on the Mac and the Retroid**; `VT3_TRACE_AUDIO=1` still prints playing buffers, peak and underruns once a second, and `VT3_DUMP_AUDIO=path` captures the mix as raw s16 stereo 48 kHz. |
| *this session* | **On-screen touch controls (Android), with auto-hide for real hardware.** A runtime-drawn overlay in the style of [rokobuljan/gamepad](https://github.com/rokobuljan/gamepad): a thumb stick lower-left (movement; also drives the d-pad so menus navigate), the A/B/X/Y diamond lower-right, LB/RB pills in the top corners, and SELECT/START pills bottom-centre. Geometry is emitted as translucent triangles through the fixed-function XYZRHW path (`vt3_gfx_draw`, `tex = 0`), so it looks the same on Vulkan and GL and scales with the frame; labels come from the public-domain 8x8 font in `src/ui/font8x8.h`. `d3d9_gpu_present()` calls `vt3_touch_frame()` after the game's frame; `input_android.c` routes touch motion (per pointer, so move + shoot works) and maps it through the same letterbox present() uses. The controls hide themselves on the first key or pad event and stay hidden (`VT3_TOUCH_FORCE=1` overrides). Verified on the Retroid (`c27c2f60`): the stick drives menu navigation and the quit dialog (5x pad-down + pad-A), buttons select, and both auto-hide paths log and clear the overlay. See `docs/TOUCH_CONTROLS.md`. |
| *this session* | **Native widescreen (Hor+) on macOS and Android.** The game ships its own widescreen mode (`WIDESCREEN = 1`, config `0x8598a0+0x122` -> engine `+0x9c`), whose camera keeps the vertical FOV and widens horizontally. `vt3shim_init()` now brings the window up first, picks a frame at the drawable's aspect (height capped at 1080), merges `DX/RES/WIDTH`/`DX/RES/HEIGHT`/`WIDESCREEN=1` into `<game_root>/vt3.ini`, and patches the camera's fixed 16:9 aspect constant (`0x6cf0e8`) to the real frame aspect (2.167 on a Galaxy S26, 2.069 on the Mac) so a non-16:9 panel is not pillarboxed. The engine flag is re-asserted every frame. The resolution goes through the game's own INI, not a D3D9 back-buffer override, because the game caches it for the per-frame viewport/HUD (an override only painted the top-left corner). `VT3_NO_WIDESCREEN` disables it, `VT3_RENDER_HEIGHT` overrides the height cap. Full reference: `docs/WIDESCREEN.md`. |
| *this session* | **Android full-display, upright frame on Adreno.** `create_swapchain()` now presents with `preTransform = IDENTITY` where supported: Android reports `currentExtent` already in the display's current orientation (3120x1440 in landscape) while `currentTransform` is still `ROTATE_90`, and the mismatch made the compositor rotate the image again (sideways, squashed). `vk_present()` ignores `VK_SUBOPTIMAL_KHR` on Android (the expected result of that choice; rebuilding would recreate the swapchain every frame). `deploy_data.sh` now `chmod -R a+rwX data2` so the app can both read the archives and write `vt3.ini`. |
| 5897344 .. 3416541 | Vulkan on the Mac through MoltenVK: render targets, viewports, clear rects and colour mask in `vk.c`; the platform picks Vulkan before the window exists (`vt3_vk_probe`), OpenGL is the fallback. |
| 1c37b9e | Vulkan's per-frame vertex/index rings were too small and silently dropped draws (2625 index drops in 100 s). Now 32 MB / 16 MB per frame; drops and the white-texture fallback warn once. |
| 8890cab | x87: rounding a 64-bit mantissa up past all ones was never detected (`1 << 64`). The result was an invalid number the guest read as NaN. It caused the NaN camera, light and bone uploads. 10 NaN uploads per 100 s match before, 0 after. |
| dce147b | Translator zeroes temporary registers. SPIR-V on Metal/Adreno leaves them undefined, which gave T-posed models and missing torsos on Android. **Every shader hash changes: regenerate `shaders.pack` after any change to `sm2_glsl.c`.** |
| 286a448 | **Adreno T-pose root cause (the real fix).** Adreno 740 reads the skinning shader's blend-indices vertex element (`UBYTE4`, bound as `R8G8B8A8_USCALED`) as zero, so the bone index `a0.x` collapsed to 0 and every skinned mesh rendered as a rigid bind/T-pose (this is separate from the `dce147b` zero-init). `d3d9_draw.c` now expands the four index bytes into a `float4` in the shim's per-draw vertex copy (stride + 12, following attribute offsets + 12). No game data or shader changed. |
| ee0d643 | Renderer now carries per-draw min/mag texture-filter state and creates point/linear/anisotropic samplers. **This did not fix the missing net**; the net root cause was sampler address mode (see `04d62fa` below). |
| bd01b0f | **Xbox 360 gamepad layout (macOS & Android).** Verified against `VT3.exe`'s `FUN_004018c0`, `FUN_00476300`, `FUN_004763c0`, and `0x0085603c` (`[12,13,14,15,2,0,3,1,4,7]`): DI button 0 (`A`) is Top Spin / Menu Select, DI button 2 (`B` and `X`) is Slice / Drop Shot / Menu Cancel, DI button 3 (`Y`) is Lob / World Tour Home, DI button 4 (`LB`/`RB`/`LT`/`RT`) is Instruct COM Partner / Incoming Mail, DI button 7 (`Start`) is Pause, and `RB`/`RT` assert `DIK_LMENU` (`0x38`) for World Tour Tour Calendar. It also mapped `Back` to `DIK_V` and left DI button 1 unmapped, which lost Change Camera (see the row below). Added `debug.vt3.swap_ab_xy` on Android and `VT3_GAMEPAD_USE_LABELS` on SDL3. |
| *this session* | **Change Camera restored on Back/Select.** `bd01b0f` left DI button 1 unmapped and its `Back`->`DIK_V` bridge fed the wrong action: `VT3.exe`'s keyboard remap (`FUN_00401bb0`) sends `DIK_V` (`0x2F`) to raw `0x1000000` -> action `0x80000` (Instruct COM Partner), while its own pad table (`FUN_004018c0`, slot 7) puts Change Camera on DI button 1 -> raw `0x10` -> action `0x200`. The shim's `fill_pad` now asserts button 1 while Back/Select is down, and the `DIK_V` bridge is gone. `VT3_SELECT` overrides the button index, `VT3_SELECT_KEY` an optional DIK offset for measuring alternatives. Verified on the Retroid (`c27c2f60`): Select toggles the close/wide camera in a live doubles match, and the A/B/X/Y/Start layout is unchanged. |
| 04d62fa | **Missing net mesh fixed.** The net's UVs span many texture tiles (24x4 for the court-net draw, measured with `VT3_TRACE_UV`; earlier notes said 30x4), while D3D9 sampler address U/V are `WRAP` (value 1). Both backends hardcoded `CLAMP_TO_EDGE`, so only UVs within the first tile rendered the net grid; the remainder sampled a transparent edge. Per-draw address modes are now carried from `SetSamplerState` into Vulkan sampler selection and GL texture wrap state. Verified on the Retroid: the grid now covers the full net. |
| *this session* | **Net mesh fixed: samplers could never reach a mip level.** The net is a 128x128 wire-textile (`tex_230`, the draw's `gl 230`) tiled 24x4 by `c14`, so at any real distance it must be sampled from a small mip — but `sampler_for` and the fallback `g.samp` never set `mipmapMode`/`lodMax`, and Vulkan defaults those to `NEAREST` and **0.0**. Every sample was hard-clamped to mip 0 no matter how far away the net was, so the fine grid minified to sub-texel and rendered as a scrambled, coarse-looking pattern (also why the earlier mip attempt `b6e14e2` could not have worked: it built a chain nothing could select — and see the row below for why it black-screened). Now: full mip chain on 2D upload (`full_mip_count`, `TRANSFER_SRC` only when `mips > 1`, per-level `barrier_mip` with each level transitioning from its own layout) **and** `mipmapMode LINEAR`, `minLod 0`, `maxLod VK_LOD_CLAMP_NONE` in both `sampler_for` and `g.samp`. Verified on the Mac (0 validation messages, clean fine mesh) and on the Retroid (`c27c2f60`): the net now matches the PC reference's uniform fine mesh, no black screen, memory unchanged (~55 MB graphics of 11.4 GB), and no frame-rate cost (A/B from the log ring buffer: 38.6 fps before, 39.5 after; thermal status 0). |
| *this session* | **Net mipmap pyramid: first attempt reverted.** The `b6e14e2` attempt black-screened the Retroid (game ran, no Vulkan errors) and was dropped by `13380c0`; the row above supersedes it. Kept for the record because the failure was misdiagnosed as a blit/barrier problem: the upload-time blit was only half of it, and the samplers could not select a mip anyway. Cube textures and render targets still use one level. |
| 7cd9a86 | `VT3_VK_DEBUG=1` routes validation-layer messages into the log (desktop). |
| e8d1a37 | DirectSound: unwritten 256-byte blocks mix as silence instead of replaying old audio, and the mixer thread asks for audio priority. Mac: 13 exact 128 ms repeats per 60 s match before, 0 after. **Not yet confirmed on the Retroid**: if the game's writer is starved there, repeats become gaps. Back out with `git revert e8d1a37`. |
| db04521 | Shadow debugging aids (below). |
| *this session* | Planar-shadow blur ran under the previous mesh's declaration (NORMAL at 12, TEXCOORD at 16, stride 24) with a 20-byte pos+uv quad, so TEXCOORD spilled (16+8 > 20) and sampled the next vertex's X as V: scrambled slivers, streaky court, missing player shadows. **Root cause:** the game draws the quad with `SetFVF(0x102)`, but the shim kept the declaration the previous mesh left set. `d3d9_device.c` now enforces D3D9's rule that an FVF and a vertex declaration are mutually exclusive (`SetFVF` clears the declaration, `SetVertexDeclaration` clears the FVF), so the quad's layout is derived from its FVF. Shim-level, so GL and Vulkan are fixed together. |
| *this session* | **Court-change / result / CONTINUE backgrounds** were the same root cause on the picture quads (also FVF `0x102`): they drew right after mesh passes, so the stale mesh declaration made the picture's position/UV read the wrong bytes — rotated ~90° with edge-clamped streaks. The `SetFVF` fix above corrects them; the previous session's heuristic in `d3d9_draw.c` (which only recognised the one stale layout) is removed. Traced the quad (`VT3_TRACE_QUAD_BB`) and compared before/after captures: result and CONTINUE backgrounds now upright and clean on GL, and the same two-attribute layout on Vulkan (verified with a Vulkan sanity run). |
| *this session* | `assets/macos/make_app.sh` bundles the Vulkan loader, SDL3 and MoltenVK into `Contents/Frameworks`, writes a relative-path MoltenVK ICD, copies `shaders.pack` into `Resources`, and ad-hoc signs. The launcher sets `VK_ICD_FILENAMES` and `VT3_SHADER_PACK` at the bundle. A missing ICD at run time still falls back to OpenGL; a missing loader library at launch (dyld failure, no fallback) no longer happens. Verified: bundled .app starts Vulkan on Apple Silicon with the bundled pack (569 programs). |
| 3269ef4 | **Android sleep/wake black screen.** When the device sleeps the window surface is destroyed (`APP_CMD_TERM_WINDOW`) and on wake a new one arrives (`APP_CMD_INIT_WINDOW`), but the renderer kept presenting to the surface built from the old, dead window — the game and its audio ran on over a black screen. `vk.c`'s `vk_present` now notices the new window and rebuilds in the right order: retire the swapchain **before** destroying the old surface (a swapchain must not outlive its surface, and `oldSwapchain` must belong to the same surface as the new swapchain), rebuild the per-image semaphores, then make a fresh surface and swapchain. A failed rebuild leaves `g.window` unset so the next frame retries; while no window exists the frame is submitted empty and the surface is left alone. **Not verified on the Retroid** (the device was offline when this was built): the builds the user tested still had the surface-first ordering, and one also had a `d3d9_gpu_present` early-return that skipped `vt3_platform_pump_events`, so `APP_CMD_INIT_WINDOW` was never delivered on wake and the screen stayed black. |
| *this session* | **Android volume HUD never appeared.** `vt3_input_android_event` returned 1 (consumed) for *every* key, so the system never saw the volume keys. Volume up/down/mute now return 0 and are left to the system. |

## Open issues, with leads

1. **Court shadows: fixed this session, needs a Retroid look.** The in-play blur now uses the quad's
   real layout (see Fixed table). Mac GL and Vulkan both show clean courts with player shadows at the
   feet on hard and clay. The old notes are kept for the record:
   - Per frame in play: clear back buffer; mask pass into target `0x20300350` (gl 1, A8R8G8B8
     1024x768; skinned and rigid draws, ONE/ONE, depth off, cull CW); one 4-vertex strip into
     `0x20322810` (gl 2, R5G6B5 1024x768) reading gl 1; two 512x512 shadow-map passes; the scene,
     which samples gl 2 (`s8`) at the same screen position as the pixel it shades.
   - That strip is a plain 2x2 box blur (VS `1b40f853`, PS `c3a461ab`, half-texel offsets, weights
     0.25). The **same shaders blur the 512x512 shadow maps, and those work.**
   - Root cause found: the in-play blur runs under the previous mesh's declaration (NORMAL at 12,
     TEXCOORD at 16) with a 20-byte pos+uv quad, so TEXCOORD spills and samples the next vertex.
     `VT3_SHADOW_COPY=1` (GL) and `VT3_DROP_OOB_ATTR=1` are now just debugging aids; the FVF /
     declaration rule below is the real fix (the earlier `d3d9_draw.c` layout quirk was a workaround,
     since removed).
   - Pitfall: `dump_targets` rebinds texture unit 0. Dump before a draw's textures are bound.
2. **Court-change / result screens: fixed this session.** Same root cause as the shadow blur on the same
   quad family: the game sets `SetFVF(0x102)` for its picture quads, but the shim left the previous
   mesh's vertex declaration set, so position/UV read the wrong bytes and the picture came out rotated
   with edge-clamped streaks. `d3d9_device.c` now makes `SetFVF` and `SetVertexDeclaration` mutually
   exclusive (as D3D9 requires), which fixes every such quad in one place. Traced with
   `VT3_TRACE_QUAD_BB` (VS/PS hash, FVF, stride, declaration): the picture quads now derive exactly two
   attributes (POSITION at 0, TEXCOORD at 12) from FVF `0x102` on both GL and Vulkan. GL before/after
   captures show the result and CONTINUE backgrounds upright, and a Vulkan sanity run renders the same
   changeover screen identically to GL (same layout, same scaling). The earlier heuristic that only
   recognised the blur's one stale layout is gone. Old notes for the record:
   - Reproduced on the RESULT and CONTINUE screens with the shadow fix in place, so it was a different
     quad/shader than the in-play blur (VSes `dce123fc`, `4a2fc5d6`, `cd2adbf0`, `80d94c77`: all
     `vs_pos = vi0; vo_T0.xy = vi1.xy; gl_Position = (x, -y, z, w)`, i.e. FVF `0x102`).
   - The NaN fix did not help (it is in the build).
3. **Menu gargle: root cause found (2026-10-23 session), fixed in the mixer (2026-11-28).**
   The station below is the diagnosis; the fix was on the output policy, not the writer. A block
   the game had not rewritten used to be faded to silence, and because *all* sound shares the one
   buffer that silenced the whole mix several times a second whenever the writer was late - the
   reason it was heard as low-volume, radio-like audio in menus and in matches. The mixer now plays
   the previous lap at full level and fades through zero only across the instant the content
   changes (a 2 ms notch). `tools/audiotest/StreamSim.c` reproduces the game's buffer and stall
   pattern and measures it: 13-30 % of the output silent and 1.5 dB of level gone before, 0 % and
   0.04 dB now, with the boundary clicks (534 per 20 s) down to 2. Host tests pass; **not heard on
   a device and no APK built from this tree** (no NDK/SDK and no game inputs in that session).
   The writer's skips themselves remain: they are the guest-lock stalls described next, and the
   safepoint scheme is what keeps them small. Everything the game plays - music and menu SFX alike - streams through ONE 73728-byte,
   48 kHz 6-channel looping DirectSound buffer; there are no secondary buffers. The game's
   single audio-writer thread stalls for 100-300 ms during menu loads (Retroid; 40-113 ms on the
   Mac), and on wake its stream writer SKIPS the region it could not write: 11-16% of Locks start
   17-70 ms past where the previous write ended. Skipped blocks then go a full 128 ms lap without
   a write, so the mixer inevitably reads them unmarked: with the gate, a 2 ms fade to silence
   and back (the gargle); with `VT3_DS_NO_GATE=1`, a 128 ms stale repeat and clicks (e8d1a37's
   original artefact). No shim timing lever can recover content the game never wrote - measured:
   raising the writer thread's priority (a since-removed `VT3_DS_WRITER_PRIO` experiment) left writer-gap percentiles unchanged (the thread is blocked on guest
   locks, not CPU-starved; the worst stalls show the whole process idle), and a true 96 ms
   read-behind (the since-removed `VT3_DS_MIX_LAG=96` experiment) left stale counts unchanged too. Device numbers, 57 s menu
   session each: gate on 654 stale events / 130-427 ms of below-full gate per second / 12 of 26
   blips shredded; no-gate 16 of 26 blips shredded; underruns 0 throughout, so the sink (AAudio,
   ring, mixer cadence) is healthy. The gate stays the default because it keeps e8d1a37's
   no-repeat property. **Found and measured (2026-10-23): the stall is the runtime's own guest
   lock (gil).** All guest threads (main/loader, audio writer, winmm timer thread) serialize on
   one pthread mutex held across whole stretches of guest code; at the release points the busy
   main thread re-won the unfair futex almost every time. The new `VT3_TRACE_SLOW=ms` trace on
   the Retroid: 74-77% of write gaps >=30 ms are covered by gil holds (the worst gaps 94-100%,
   tid 1), the winmm timer fires 100-360 ms late inside the same windows, and no slow file read
   or single texture op explains them (converts <=23 ms; the big holds are chains of 8-17 ms
   holds with sub-ms re-acquires - the writer loses every handoff). Tried and **reverted after a
   listening A/B on the Retroid (2026-10-23)**: `gil_handoff` sleeping 2000 us instead of 50 us
   (traces improved: below-full gate 3501 -> 866 ms a minute, write gaps p99 120 -> 40 ms) and
   priming the 40 ms device ring with 30 ms of silence. Both sounded worse - more crackle - than
   the same build without them. Likely reason for the prime: it leaves the mixer only 10 ms of
   ring, so it falls behind its timeline and resyncs (an audible jump). The trace numbers did
   not predict what the ear heard; judge audio changes by listening. `VT3_GIL_YIELD_US` stays
   as an override with the 50 us default. Remaining: the worst menu loads still hold the gil in
   one unbroken 100-456 ms run (pure guest code with no shim call to hand off at), so gate dips
   persist at loads at a lower level. Trace recipe: `VT3_TRACE_AUDIO=1` in `vt3.env`, drive menus, then read the
   per-second `stale N events at byte B` lines against the Lock timeline; `VT3_DUMP_AUDIO` captures
   the mix for envelope analysis (bursts with internal 1 ms zeros = shredded blips). |
4. **Net: fixed this session** (see Fixed table). `04d62fa` fixed the missing U/V `WRAP` address mode
   so the 24x4 tiled net mesh renders across the full court, and the row above fixes the sampler LOD
   that clamped every sample to mip 0 (the coarse/scrambled grid). Both verified on the Retroid
   against the PC reference: a uniform fine mesh, no shimmer. Remaining: **shadows duplicated** was
   reported on Android before the zero-init fix; re-check with the current build.
5. **Screen shape.** The game should render cleanly at 4:3, 16:10, 16:9, 18:9 and 19.5:9. Letterbox
   is the right default (`runtime/src/render/letterbox.c`; integer mode ignores the display aspect,
   off by default). True widescreen needs a Hor+ change to the game's projection (guest code); size
   it by finding where the game sets its projection matrix. The Retroid is 1280x960, so 4:3 today.
6. **Packaging: done this session** (see Fixed table). Still to do: test the bundled .app on a Mac
   without Homebrew's SDL3/Vulkan/MoltenVK to prove it launches there.
7. Vulkan memory is about 128 MB host-visible (two frames of rings): watch it on the Retroid.
   MoltenVK logs "Metal does not support disabling primitive restart" (harmless).
8. Frame rate on the Retroid (2026-10-24): **~80-90 fps median in an Exhibition match**, 9-12
   frames a second over 20 ms. The GPU takes ~4-5.6 ms a frame, so the limit is CPU. Profile
   (simpleperf, before the SSE work): `fn_00421e90` (cloth solver, mostly SSE) 26.7%, memcpy 8.9%
   (vk_draw_program_impl 31% of it, d3d9_draw 17%, the game's own copies the rest), d3d9_draw
   8.5%, vt_fst32_rc 3.7% (the CRI audio thread stores with RC = toward zero; now inline).
   `ae97d87` keeps SSE registers in locals: on the Mac it cut the cloth solver from 17% to 7% of
   the game thread, and on the Retroid it measured 81/90 fps against 79/59 for the same runtime
   without it (noisy: venue and opponent vary). The runs: `/tmp/vt3run.sh NAME SECS ENVFILE`, then
   `python3 /tmp/vt3an.py /tmp/vt3_NAME/logcat.txt` (both outside the repo). Compare within one
   sitting and check `Thermal Status` first.
9. Route flake: the Tournament route sometimes never reaches a match (about 59-62 textures at the
   last key, no error), more often while a build is using the CPU. Rerun.

## Build and test

```bash
PY="/Users/heath/Virtua Tennis 3/tools/venv/bin/python"     # venv lives outside the repo
# Mac build (about 3 s; a new OUT dir reuses the translated vt3.c object)
$PY tools/recomp/build_native.py ../dump/recomp/vt3_x
# Run a match and capture: BIN OUTDIR SECS SHOT_TIMES...   (Vulkan needs the SPIR-V pack)
VT3_SHADER_PACK=../dump/android/shaders.pack PLAY_POINTS=1 \
  tools/recomp/run_match.sh ../dump/recomp/vt3_x/vt3_native ../dump/recomp/runs/x 60 45
# OpenGL for comparison: add VT3_RENDERER=gl
# Regenerate the pack after any translator change (about a minute)
$PY tools/formats/shaders/gen_spirv_pack.py ../dump/android/shaders.pack
```

- The route is Tournament with quiet waits; in play by about 28 s; the venue and opponent are random
  each run, so only same-run or same-venue frames compare directly.
- Validation: `VT3_VK_DEBUG=1 VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation
  VK_LAYER_PATH=/opt/homebrew/opt/vulkan-validationlayers/share/vulkan/explicit_layer.d`.
- Homebrew: `molten-vk vulkan-loader vulkan-headers vulkan-validationlayers glslang`.
- Run one game at a time and check `pgrep -x vt3_native`: concurrent runs skew timing and audio.

**From scratch** (what players run; no files from `../dump`): `python build.py android --exe VT3.exe`
translates with `tools/recomp/vt3_seeds.txt` (function entries, addresses only, from the Ghidra
dump) and `tools/recomp/vt3_table_sizes.txt`, extracts the SM2 blobs from VT3.exe for the shader
pack, then runs the CMake and APK steps below into `build/`. The output matches the maintainer
build (`../dump/recomp/vt3_nocd/vt3.c` was re-translated on 2026-11-02).

**Android** (configure once from the repo root; use a build dir for this tree):
```bash
ANDROID_NDK=/opt/homebrew/share/android-ndk cmake -S runtime -B ../dump/android/cmake-arm64-main \
  -DCMAKE_TOOLCHAIN_FILE=/opt/homebrew/share/android-ndk/build/cmake/android.toolchain.cmake \
  -DANDROID_PLATFORM=android-29 -DANDROID_ABI=arm64-v8a \
  -DVT3_GAME_DIR="/Users/heath/Virtua Tennis 3/dump/recomp/vt3_nocd" -G Ninja
cmake --build ../dump/android/cmake-arm64-main --target vt3android -j 8   # 5-10 min: huge vt3.c
/opt/homebrew/share/android-ndk/toolchains/llvm/prebuilt/darwin-x86_64/bin/llvm-strip \
  -o ../dump/android/libvt3android-stripped.so ../dump/android/cmake-arm64-main/libvt3android.so
$PY android/build_apk.py game vt3android --so ../dump/android/libvt3android-stripped.so --asset ../dump/android/shaders.pack --install c27c2f60
# First launch opens the installer (pick the ISO and VT3.exe); deploy_data.sh + touch files/install.ok skips it.
adb -s c27c2f60 push ../dump/android/shaders.pack /sdcard/Android/data/net.vt3port.game/files/shaders.pack
adb -s c27c2f60 push ../dump/android/vt3.env /sdcard/Android/data/net.vt3port.game/files/vt3.env
adb -s c27c2f60 shell am force-stop net.vt3port.game   # avoid a monkey relaunch racing a live game
adb -s c27c2f60 shell monkey -p net.vt3port.game -c android.intent.category.LAUNCHER 1
```
Push the pack **before** launching. `VT3_GAME_DIR` must be absolute (CMake resolves a relative one
under the build dir and cannot find `../dump/recomp/vt3_nocd/vt3.c`). Bare `llvm-strip` is not on
`PATH`; use the NDK's. The game reads `VT3_*` switches from `vt3.env` (KEY=VALUE) on the device, since
there is no shell to set the environment. Wake the Retroid with `input keyevent 224` and a swipe up,
sleep it with `keyevent 223`; `adb exec-out screencap -p > shot.png` is black while it dozes.

**Game data permissions.** `adb push` creates the `data2` tree owned by `shell:ext_data_rw` with mode
`2770`. On some devices (verified on a Galaxy S26, Android 16) the app process does not get the
`ext_data_rw` supplementary group, so it can traverse its own `files/` dir but not the pushed `data2/`
subtree: `GetFileAttributesA` fails with `EACCES` and the game reports every `*.XPAC` as missing.
Make the pushed tree world-readable and world-writable after any data push (`a+rwX`, not just
`a+rX`, because the shim also writes its `vt3.ini` widescreen config into `data2/`):
```bash
adb -s SERIAL shell chmod -R a+rwX /sdcard/Android/data/net.vt3port.game/files/data2
```
`image.bin` and `shaders.pack` are pushed as mode 666 and are readable either way; only the
directories need it. Do not `chmod` `files/` itself — the FUSE sdcard rejects it and it already
belongs to the app. `android/deploy_data.sh` does this at the end of every push.

## Debug toolbox (env vars, all off by default)

Shaders are named by an FNV-1a hash of their bytecode. The same 32-bit hash over a file in
`../dump/runtime/shaders/bin/*.bin` finds it; `../dump/android/tools/vt3sm2 IN.bin OUT.glsl` prints
the GLSL.

| Variable | What it does |
|---|---|
| `VT3_TRACE_DRAW=N`, `_AFTER=s`, `_MIN=prims`, `VT3_TRACE_HASH=hex` | Per-draw trace. The hash filter only applies with the draw trace on. |
| `VT3_TRACE_QUAD=1` | Layout, raw vertices, constants and state of small draws into off-screen targets. |
| `VT3_TRACE_QUAD_BB=s` | The same for small draws into the back buffer (screen pictures such as the changeover / result background), deduplicated by shader and layout; waits `s` seconds first, `0` for the whole run. |
| `VT3_TRACE_UV=1` | For the draws `VT3_TRACE_HASH` names: each float attribute's raw vertex span and its span after the `c14` UV scale (`vo_T0 = vi1 * c14`), plus the shader hashes. Use it to tell "the UVs in the buffer are wrong" from "the constant scaling is wrong"; the draw trace above now prints `c14` and each sampler's min/mag/address state too. |
| `VT3_DUMP_RT=dir`, `VT3_DUMP_RT_AT=s` (GL) | Write every 8-bit render target to TGA once. |
| `VT3_DUMP_QUAD=dir` (GL) | The same, just before and after the mask blur draw (`pre_` / `post_` files). |
| `VT3_SHADOW_COPY=1` (GL) | Replace the mask blur with a copy. |
| `VT3_DROP_OOB_ATTR=1` | Leave out vertex-declaration elements past the end of the vertex. |
| `VT3_TRACE_BLUR=1` (GL) | GL error, framebuffer status and scissor after the blur draw. |
| `VT3_VK_DEBUG=1` | Validation messages into the log (desktop Vulkan). |
| `VT3_SKIN_CHECK=N`, `VT3_PIXEL=...`, `VT3_DUMP_TEX=dir`, `VT3_TRACE_NAN`, `VT3_TRACE_RTSEQ`, `_STRETCH`, `_FPS` | As before: CPU skinning check, pixel watch, texture dump, NaN uploads, target sequence, copies, frame rate. |
| `VT3_SKIP_MESH`, `VT3_SKIP_TARGET=WxH`, `VT3_NO_VSM`, `VT3_SKIN_NOCULL`, `VT3_SKIN_FLIPCULL` | State experiments. |
| `VT3_TRACE_AUDIO`, `VT3_DUMP_AUDIO=file` | Audio trace; raw s16 stereo 48 kHz dump of the mix. With the trace on, the once-a-second line also carries `t=` (wall clock, for aligning with dumps), ring fill, mixer-timeline gap, resync count and underruns, and one per-buffer line: size/format/loop, cumulative Lock/Play counts, milliseconds below-full gate, stale events (transitions of the stale-block gate) with the byte they hit, and the mixer's read-behind versus the game's play cursor. See the "Menu gargle" note under Open issues. |
| `VT3_DS_NO_GATE=1` | Pin the stale-block gate open: the mixer ignores the fresh marks, so an unwritten block replays the previous lap (the pre-e8d1a37 behaviour: 128 ms repeats and clicks) instead of fading to silence. A/B experiment for what the gate itself contributes. |
| `VT3_TRACE_SLOW=ms` | Slow-call trace with that threshold in ms: every guest-lock hold that long at release ("gil hold: tid T held N ms"), a thread's wait for the lock itself ("gil acquire"), ReadFile/CreateFileA calls that long with the current holder's tid, winmm timers firing that long past due ("timer late"), and texture create/upload/convert ops that long. This is what traced the menu gargle to the guest lock; the default build logs none of it. |
| `VT3_GIL_YIELD_US=us` | Sleep in `gil_handoff` after releasing the guest lock (default 50). 2000 measured better in traces but sounded worse on the Retroid. Wider means the waiters (audio writer, winmm timer) win the lock; 50 us measured much worse for audio, 0 starves waiters for seconds. |
| `VT3_GIL_HANDOFF=0` | Turns OFF the directed guest-lock handoff (on by default since 2026-10-24): `gil_handoff` keeps the lock when nobody waits for it, otherwise unlocks and spins until another thread holds it (at most 1 ms). Threads in a condition wait count as waiters from the broadcast that wakes them. Retroid, same APK: match median 96 fps against 88-89 off, frames over 20 ms 1/s against 3-8/s, gated audio silence 2.9-3.9 against 6.3-10.3 s a minute. |
| `VT3_NATIVE=0\|check` | The hand-written native bodies (`rt/vt3native.c`) are on by default; `0` turns them off; `check` runs native and translated from the same input for `VT3_NATIVE_CHECKS` calls (default 50), keeps the translated result, logs the first difference, and switches to native only if all matched. Safepoints are held off while a call is checked (`VT3_SAFEPOINT_MS=0` is no longer needed, and currently stalls loading). It snapshots about 1 GiB twice per call, so Mac only; the reverb's checks run from boot on the audio thread and stall loading for about a minute, so check cloth in a separate run. |
| `VT3_FPS_CAP=hz` | Software frame cap. Mac default 60; Android default none, since FIFO paces to the panel (120 Hz on the Retroid). Retroid, 3 rotated pairs: no cap gave 120.0 fps median (p10 118.5, no frame over 20 ms, longest 15.5 ms) against 97-105 with the old 120 cap; gated audio was the same (1.4 s a minute). Menus also hold 120 without it (101-105 with it). Tried and dropped: a 60 cap for light (menu) frames, whose menu audio gaps grew from 1.7-3.5 to 6.6-8.2 s a minute. |
| `VT3_SPIN_EVERY=n` | Lend the guest lock on every n-th polling call (EnterCriticalSection, QueryPerformanceCounter, PeekMessage...). Default 0, never. It was 64: an off-CPU profile showed the game thread spending 11% of its time in those lends, waiting for the lock to come back. Retroid, 3 rotated runs each with native cloth: 0 gave 102.6 fps and 1.44 s of gated audio a minute; 64 gave 89.1 fps and 1.17 s; 1024 gave 103.5 fps and 2.14 s. Mac with 0: matches play, no audio starvation. Tried and dropped: skipping safepoints while the thread holds a critical section starved the audio thread completely (the game thread holds one almost all the time). |
| `VT3_SAFEPOINT_MS=ms` | With the handoff on, loop back edges in the translated code (`VT_SAFEPOINT`) lend the lock when it has been held this long without a break and somebody waits; a 1 ms ticker thread sets the request, also for timed waits that expired. Default 8; 0 turns safepoints off. Two rotated sweeps, 8 ms against 0: gated silence 0.9-1.7 against 2.9-4.2 s a minute, match 73-93 against 82-98 fps (about 10% slower). That trade is the owner's call by ear; `VT3_SAFEPOINT_MS=0` in vt3.env keeps the handoff without safepoints. Tried and dropped: requesting safepoints only after 25 ms without a Present (to spare the match) took the audio gain away with the cost (0.9-4.0 s gated, same as off), so the starving holds are between ordinary frames, not only in loads. Also tried and dropped: releasing the guest lock during the frame limiter's sleep at the end of present (Mac, same binary: gated silence 8.7-9.7 s a minute against 0.6 with the lock kept), so the game's audio depends on how the threads interleave, not just on lock time. 4 ms cost 15-30 fps; requesting on every waiter ran matches at 11 fps. |
| `VT3_VK_CACHED=1` (dropped, not in the code) | Put the vertex, index and uniform rings in cached coherent memory (Adreno type 6, flags 0xf) instead of uncached coherent. Retroid, 4 rotated pairs with native cloth: 84.1 against 88.1 fps, no better. The memory types are now logged at start-up. |
| `VT3_ANISO=N` | Cap anisotropic filtering at N (default: the device maximum, 16x). Retroid, 3 rotated runs each of 16/4/2 at 120 fps: GPU 4.75-5.66 ms against 3.86-4.64 ms, but draws per frame varied 197-390 between runs and GPU time per draw was the same, so no clear saving; the default stays. |
| `VT3_VB_CACHE=1` (branch `exp/vb-cache`, not merged) | Keeps static vertex buffers on the GPU instead of copying them through the ring per draw. Works (82% of draws hit, 5 MB) but measured slower on the Retroid: 84-88 fps against 89-95, frames over 20 ms 10-11/s against 3-9/s. Per-buffer host-visible allocations, probably uncached for GPU reads. |
| `VT3_DS_HOLD=1` (branch `exp/ds-hold`, not merged) | Pins a looping buffer's clock where the mixer meets an unwritten block. Measured worse: gated silence 18-24 s a minute against 8-9 s plain and 3 s with `VT3_GIL_HANDOFF=1` alone (Retroid, menus plus a match, `VT3_TRACE_AUDIO`). Do not retry as is. |
| `VT3_TRACE_READS=1` | Log every ReadFile of 4 KB or more with its file offset. |
| `VT3_INPUT_SCRIPT` | `t:KEY` absolute, `wN[@T]:KEY` quiet wait, `rN:KEY` repeat. |
| `VT3_TOUCH`, `VT3_TOUCH_FORCE`, `VT3_TOUCH_SCALE`, `VT3_TOUCH_ALPHA`, `VT3_TOUCH_COLOR`, `VT3_TOUCH_DEBUG` | On-screen touch controls (Android; `VT3_TOUCH=1` also draws them on the desktop for a layout check). See `docs/TOUCH_CONTROLS.md`. |

Ruled out this session (do not retry): swapped sin/cos (only `fsin`/`fcos` are lowered), the D3DX
matrix routines (match the documented formulas), `texldp` (handled), alpha-test scale (same in both
backends), vertex formats (all supported on MoltenVK), uniform descriptor ranges (exact block sizes
**black out the 3D scene**; keep the whole slot, `UBO_SLOT` since 710c0fd), the cull/front-face mapping (swapping it did not
help), stencil (the shim never enables it), bone palettes (identical on GL and Vulkan).

## Working with models

- **Claude subagents** (read-only Explore agents are cheap) for code reading. Verify what they say.
- **OpenCode free models:** `/Applications/OpenCode.app/Contents/Resources/opencode-cli run -m
  opencode/<model> --file <attachment> "<prompt>"`. Models that answered well: `deepseek-v4.1-flash-free`,
  `glm-5.3-flash-free`, `muse-spark-1.3-contributor-free`, `big-pickle`, `longcat-2.5-preview-free`,
  `mimo-v2.6-flash-free`. `nemotron-3-ultra-free` timed out (504). They mis-cite line numbers and
  sometimes propose fixes that contradict the code; use them for hypotheses, then check. Write the
  run into a script file and start it as a background job: a foreground call that times out kills
  its children, and the output files come back empty.
- **Antigravity** (`/Applications/Gemini.app/Contents/Helpers/agy --model gemini-3.8-flash-high
  --print='<prompt>'`): headless mode cannot read files or run shell commands, and
  `--dangerously-skip-permissions` is blocked here. Paste code into the prompt for review.
- Use sibling worktrees (`git worktree add ../vt3-port-x -b x main`) for long agent tasks so the
  build and capture paths still resolve. Worktrees `vt3-port-vk`, `vt3-port-audio`, `vt3-port-wip`
  and `.claude/worktrees/agent-*` are left over; delete with `git worktree remove` when done. The
  earlier uncommitted work is kept as `../wip-antigravity-2026-10-16.patch` (not for merging: races
  and a stale-object build bug).
- A stray `dis.py` in the Claude scratchpad shadows Python's `dis`; run helper scripts with `python -I`.

## Game facts worth knowing

- Textures come from relocated `.cog`/`.gog` packs (DDS loader `FUN_0040ba10`); outfits are chosen
  by pack index (`FUN_004094b0`), not tinted. Ghidra decompile: `../dump/recomp/vt3_nocd101_all.c`.
- Player cloth uses two vertex streams (UVs in 0, simulated positions and normals in 1).
- `loop aL, iN` bounds come from the shader's own `defi`; the draw record carries no integer constants.
- The streaming music buffer is 48 kHz, 6 channels, 16-bit, 128 ms; the game writes 70-100 ms ahead.
- Key shaders: skinned body VS `98f59399` (4 bones), 2-bone VS `2e3a60a2`, body PS `c62249b4`, cloth
  VS `3ee6cb60`, mask blur VS `1b40f853` / PS `c3a461ab`.

## Conventions

- Commits use the noreply identity (`191880570+hjcoggan@users.noreply.github.com`) and end with the
  Co-Authored-By trailer the session names. Push reviewed progress. Never commit game data.
- Builds take seconds: build inline. Long self-contained investigations go to subagents.

## Roadmap: audio scheduling and Android lifecycle (2026-11-20)

Status: implemented and host-tested; **not built for Android and not heard on the device** (this
session had no NDK/SDK/JDK and no `VT3.exe`/game data, so nothing could be compiled for arm64 and no
APK was produced). Nothing below claims the menu sound is fixed.

Two commits:

| Commit | Scope |
|---|---|
| `474e281` | `runtime/shim/src/dsound_stub.c`, `runtime/shim/include/win32/dsound.h`, `runtime/include/vt3/vt3_audio.h`, `runtime/src/audio/audio_android.c`, `runtime/src/audio/audio_sdl.c`, `runtime/src/audio/ringbuf.c`, `runtime/tests/selftest.c` |
| `8a1570b` | `runtime/src/platform/platform_android.c` |

### Audio scheduling (phase 3)

- **Guest writes were waiting for the DSP pass.** The mixer held `g_mu` across every active buffer
  (up to 960 frames) *and* the trace's `printf`. It now takes a snapshot under `g_mu` (`ds_mix_job`),
  renders each buffer with the lock released, and reacquires it only to commit. Guest
  `Lock`/`GetCurrentPosition`/`Set*` now wait for a few `memcpy`s, not for mixing.
- **Lifetime is explicit.** A snapshotted buffer is `pinned`; `Release` mid-chunk sets `dead` and the
  mixer frees it after the commit (`g_graveyard`), so a guest `Release` never blocks and no pointer
  outlives its object. `mix_seq` drops a chunk that raced `Play`/`Stop`/`SetCurrentPosition`/
  `SetFormat`/`SetFrequency`; `Play` bumps it only when playback actually starts.
- **Late is no longer the same as stale.** An unmarked block keeps the gate open for
  `VT3_MIX_GRACE_FRAMES` (144 output frames, 3 ms) once per stale stretch. A writer that is one lock
  acquisition behind now costs nothing; a writer that never arrives still closes the gate, so
  e8d1a37's no-replay property holds. `Play`/`SetCurrentPosition` re-arm the grace.
- **Background no longer jumps the stream.** `sync_pause_locked()` freezes the mixer timeline and
  every `play_ns` while `vt3_audio_is_paused()`, and shifts them by exactly the pause on the first
  call after resume. It runs from the mixer *and* from `guest_lock()`, so the game's audio-writer
  thread (which runs on its own and does not go through the pump) cannot advance the stream in the
  background or observe a cursor the mixer disagrees with at the resume boundary.
- **Recovery is not final any more.** A failed first open keeps the object and returns success, so the
  pump can retry (a busy or not-yet-ready output no longer means a silent session). A failed reopen
  sets `lost` again and backs off 250 ms, then 1 s. The ring is dropped when a new stream opens
  (`vt3_rb_reset`), because its content was produced for the dead one. A reopen is skipped while the
  app is paused and retried on resume.
- **Sink diagnostics.** A callback that read nothing at all is now counted as `starved`, separately
  from a partial read (`underruns`); the old "underruns 0" hid a gated or starved sink.

`VT3_TRACE_AUDIO=1`, once a second, now prints: playing buffers, peak, underruns, **starved**, ring
fill, gap, resyncs, **guest lock takes/avg/max**, and per buffer: locks, plays, below-full gate ms,
stale events and their byte, **writer-skipped regions and their audio duration**, read-behind.
`VT3_DS_NO_GATE=1` still ignores the write marks for A/B.

### Android lifecycle (phase 4)

- `vt3_platform_init` waited in `ALooper_pollOnce(-1)` for ever when no surface arrived. It now waits
  at most 10 s (`INIT_WINDOW_TIMEOUT_MS`) in 100 ms slices, processes destroy requests, and returns
  -1 with a diagnostic. The shim already falls back to headless, so the game reports it instead of
  hanging.
- One pause state (`g_paused` from `APP_CMD_PAUSE`/`APP_CMD_RESUME`, plus `g_window` from
  `APP_CMD_INIT_WINDOW`/`APP_CMD_TERM_WINDOW`) feeds `apply_audio_state()`. Consequences: audio stops
  before the surface is destroyed; the blocking "no window" wait restores the real state instead of
  resuming unconditionally; `APP_CMD_DESTROY` and shutdown pause; a new window queues
  `VT3_EV_RESIZE`; `vt3_audio_recover()` still runs every pump.

### Verification

Run here (host x86-64, gcc):

- `shim/src/dsound_stub.c` and the other changed C files compile with `-Wall -Wextra`; the two
  Android-only files (`audio_android.c`, `platform_android.c`) were syntax-checked against minimal
  stand-in AAudio/NDK headers. **This is not an NDK build.**
- `tests/selftest.c` linked against the shim and the non-platform core sources (no SDL3/CMake in this
  environment) with a stub audio backend: all groups pass, including the new grace-window, fade-out,
  `ds_writer_gap` and re-armed-grace checks. Exit 77 = unit checks passed, ADX skipped (no path).
- ASan stress harness (local, not committed): a writer thread hammering
  `Lock`/`Unlock`/`GetCurrentPosition`/`SetVolume` plus a thread doing create → `Play` → `Release`
  churn while the mixer renders, 3 s. No use-after-free, no double free. Deliberately not TSan: the
  game-writes-while-the-mixer-reads race is the sound-card model and would be reported by design.

Not run, and required before claiming anything about the sound: `python build.py android` (or
`build_apk.py`), `adb install`, and a listen.

### Remaining limitations / device tests owed

1. ~~The grace is a perceptual change that has not been heard.~~ Superseded 2026-11-28: the grace
   is gone. An unrewritten block is played (the previous lap) and only the content change is
   notched; `StreamSim` measures the level instead of the ear (`docs/audio-pipeline.md`). Still to
   hear on a device.
2. **Skipped writes are still unrecoverable.** The trace now separates them from sink trouble, but a
   region the game never wrote cannot be mixed. The worst menu loads still hold the guest lock in one
   unbroken 100-456 ms run with no shim call to hand off at; that is guest code, not this layer.
3. **Pause assumes the writer stops too.** If the game's audio thread keeps writing during a long
   background, its stream is frozen and resumes from where it stopped: intentional continuity, but it
   means the resume point is not "live" content.
4. **Device checklist:** background/resume with music playing (no jump, no burst, no silence);
   lock/unlock screen and sleep/wake (window destroyed and recreated); Bluetooth connect/disconnect
   during a match (reopen, and the retry path when the new route is busy); volume keys; a cold start
   where another app holds the output (should start silent and come in once the pump reopens).

## Build environment and Android verification (2026-11-20)

This section records what a Linux x86-64 cloud VM with no root, no device and no copy of the game
could and could not establish. It replaces the "stand-in headers" note above with a real NDK build.

### Toolchain restored (user-space, no root)

- CMake 3.31.6 and Ninja 1.12.1 from their release tarballs.
- Temurin JDK 21.0.13, `ANDROID_HOME` with `cmdline-tools` 13114758, `platform-tools`, `platforms;android-35`
  and `build-tools;36.1.0`.
- NDK **30.0.16248370** (clang 21.0.0), the version the port is tested with, `aarch64-linux-android29`.
- `glslangValidator` 16.4.0, extracted from the Ubuntu `glslang-tools` package with `dpkg -x` (no `apt`
  without root), plus `pefile` and `capstone` in a local target directory for `recomp.py`.
- With those on `PATH`/`ANDROID_HOME`/`ANDROID_NDK_HOME`/`JAVA_HOME`, every `need()` preflight check in
  `build.py android` passes; the build then stops at `translate()`, the first step, for want of `VT3.exe`.

### Compiled for the device (arm64-v8a)

- All 43 translation units of the runtime and shim — `VT3_CORE_COMMON`, the Android platform set
  (`audio_android.c`, `input_android.c`, `platform_android.c`, `vk.c`), all 27 shim sources, and the
  generated `vt3_shim_adapters.c` (575 adapters) — compile with NDK clang against real AAudio, Vulkan
  and `native_app_glue` headers, `-O2 -std=gnu11 -Wall -Wextra -fno-plt -fno-stack-protector`. Result:
  43 ok, 0 failed, 1 warning, a pre-existing signed/unsigned comparison at `d3d9_draw.c:1062`.
- `vt3selftest_android` links as an AArch64 PIE (`tests/selftest.c` + `tests/android_selftest_main.c`
  over the same objects, `-landroid -llog -laaudio -lvulkan -lm`). It was **not run**: no arm64 device,
  no emulator and no `qemu-user` here. Building it is not the same as it passing.
- The published link line `cmake --build ... --target vt3android` was not exercised, because `vt3.c`
  (100 MB of translated game) can only be generated from `VT3.exe`. The `vt3android` link itself is
  therefore unproven, though every object it consumes compiles.

### Packaging and signing chain verified

`android/build_apk.py` was run end to end with a placeholder `libvt3android.so` (since deleted):
`aapt2 compile`/`link` over the real `res/` and manifest, `javac --release 11` of `Settings`,
`GraphicsProfile`, `ThermalWatch`, `Installer` and the generated `R`, `d8 --min-api 29`, the
`jni/install.c` + vendored unshield library, `zipalign -p 4`, `keytool` for a debug key, and
`apksigner sign`. `apksigner verify --print-certs` accepts the result; `aapt2 dump badging` reports
`net.vt3port.game` 0.2.0, minSdk 29, targetSdk 35, label `VT3`, and the 16 KB page-size flag is on
both libraries. The throwaway key and the shell APK were removed: signing the real APK with a
fresh key would strand any installed copy (`INSTALL_FAILED_UPDATE_INCOMPATIBLE`).

### Still blocking the APK and the device tests

1. **No `VT3.exe`.** The repository ships no game code by design; `build.py` hashes the translated
   image against `52be3cda…` and refuses anything else. A retail executable cannot be fetched here.
   Supply your own English v1.0.1 `VT3.exe` and rerun `python build.py android --exe VT3.exe`.
2. **No device and no disc image.** The APK installs without game data and unpacks the disc on first
   run, so `adb install` plus a phone with the ISO is needed for every item on the checklist above.
3. **Nothing in this section proves audio.** Compilation, linking and signing say the code builds for
   ARM64 and packages correctly; they say nothing about whether it sounds right, resumes, or survives
   a Bluetooth route change. Those are still owed to the device checklist.

## Storage access: All files access and the SAF fallback (2026-11-20)

The installer used to need no storage permission at all: the system picker returned a file, its
descriptor was unpacked into `getExternalFilesDir(null)`, and the native runtime only ever saw that
path. That stays the default. Two optional shortcuts now sit behind Android 11's **All files access**,
and a folder picked without that permission is copied instead of read in place.

### What the screen does

- **All files access.** Declared in the manifest, requested only from a button that opens the per-app
  `ACTION_MANAGE_APP_ALL_FILES_ACCESS_PERMISSION` screen (the whole-list screen is the fallback),
  and reported with `Environment.isExternalStorageManager()`. That answer is asked of the system in
  `onResume` every time the player comes back, because opening the settings screen proves nothing.
  The permission is never requested automatically, and the wording changes once it has been asked
  so a second look is the player's choice, not a repeated prompt.
- **Folder source.** With the permission, an in-app browser walks the shared volume and a folder is
  used where it lies (a real POSIX path, checked for the `Resource` tree). Without it, the same
  button opens `ACTION_OPEN_DOCUMENT_TREE`, the grant is persisted with
  `takePersistableUriPermission`, and the tree is copied through `DocumentsContract` into
  `<install>/data2`. A revoked or deleted tree is detected by a live query — at pick time, on every
  resume, and again immediately before the copy — and reported as such instead of failing halfway.
- **Install folder.** `data2` can go to a folder of the player's choice, which needs the same
  permission because the runtime must be able to open it. The chosen path is written to
  `<root>/game_root`; `android_entry.c` reads that marker and falls back to `<root>/data2` if the
  path is gone or unreadable, so a stale marker cannot stop the game launching. `image.bin` and the
  shader pack stay in app storage.

### Where it is enforced

`install()` refuses to touch anything until every path it will use has been proven: destination
writable and with 5 GB free, source folder present and readable (or the SAF tree still answering a
query), and the whole grant re-checked when the destination is outside app storage. `install.ok` is
written only after `<data2>/Resource` exists, so no code path can report a successful install that
the runtime cannot read. Every entry point catches `Throwable` and leaves the buttons enabled with a
message, which is the retry path.

### Policy

All files access is a restricted permission on Google Play. Its policy allows file managers,
backup/restore, antivirus, document management, on-device search, encryption and device migration,
and names user-picked files as a case for the Storage Access Framework
(<https://support.google.com/googleplay/android-developer/answer/10467955>). An installer for a game
is not on that list, so this project does not assume approval: a Play build should delete the single
`uses-permission` line and keep the picker path, which needs no permission and is what the code does
by default. `README.md` states this.

### Verification actually run

- `javac --release 11 -Xlint:all` over every class with the generated `R`: clean, apart from four
  pre-existing deprecation warnings (`getDefaultDisplay`, `getRealMetrics`, `onBackPressed`).
- The real packaging path (`android/build_apk.py`) with a placeholder `.so`: `aapt2 compile`/`link`
  resolves the new card and its ids and strings, `d8` dexes `Installer$Take` and `StorageAccess`, and
  `apksigner verify` accepts the result. `aapt2 dump permissions` shows exactly one permission,
  `MANAGE_EXTERNAL_STORAGE`. The shell APK and the throwaway key were deleted afterwards.
- `android_entry.c` compiles for arm64-v8a with NDK clang, `-Wall -Wextra`, no warnings.
- The host self-test was not re-run: nothing under `runtime/` other than `android_entry.c` changed,
  and that file is not part of the host build.

### Not verified, and it matters

No device ran this. The permission flow (grant, deny, revoke while backgrounded), the SAF grant
surviving a reboot, a copy of a multi-GB folder, and the `game_root` fallback are all unexercised, and
so is the Android 11-16 range the requirement asks for: only the API-35 `android.jar` and the API-29
NDK target were available here. Until those run on hardware, treat the storage work as compiled and
packaged, not as working. A large folder copy also has no resume: an interrupted copy is redone from
the start on the next attempt.

## Diagnostics: one log and a TXT report (2026-11-20)

A support problem used to leave nothing behind on the device: native logs went to logcat, which the
average player never sees, and nothing survived a restart. The app now owns a single diagnostic log,
a native metrics snapshot and a report the player can save or share.

### How it is built

- **One async logger on each side.** `runtime/src/core/log.c` is a 512-slot ring (bounded, drop-and-
  count) drained by one writer thread. Producers only format and copy; no frame or AAudio callback
  ever touches storage. `DiagCore` is the Java side of the same contract: a 1024-entry queue, one
  writer thread, rotating files. Neither side blocks on I/O.
- **The two logs are one file.** `JNI_OnLoad` in `runtime/src/platform/android_jni.c` caches the
  `DiagLog` class and its static `nativeWrite` while the library is loaded (the only moment
  `FindClass` sees app classes). The native writer thread attaches once and calls it, so native and
  Android entries land in the same rotating file with the same timestamp and severity. If the class
  is unreachable the logger keeps logcat.
- **Entry shape:** timestamp, severity (`DEBUG`/`INFO`/`WARN`/`ERROR`/`FATAL`), component, optional
  numeric error code, message, optional stack trace. `VT3_CERROR("vulkan", result, ...)` and the
  other component macros are used in the renderer, AAudio, lifecycle, installer and settings code;
  older untagged calls still work as component `runtime`.
- **Metrics without file work on the game thread.** `runtime/src/core/diag.c` keeps a per-frame
  millisecond histogram (atomically, one increment per presented frame), lifecycle counters, GPU
  identity and API, instance extensions, Vulkan error count and an audio sample, and writes
  `diag_metrics.txt` (write + rename) at most once a second from the platform pump. The report reads
  that file. p50/p95/max come from the histogram, so they are real measurements, not estimates.
- **Detailed mode** is one marker (`diag_detail`, or `VT3_LOG_DETAIL`): DEBUG entries are dropped
  before they reach the ring otherwise, so normal play does not log per-frame noise.
- **Survives a restart:** `last_error.txt` keeps the newest warning/error; a `session.txt` marker
  detects an unclean previous session; `crash.txt` is written by the Java uncaught-exception handler
  before it delegates; a native signal handler writes one `FATAL native crash: SIG…` line with
  `write(2)` to `native_crash.txt`, because the async logger cannot be trusted once the process is
  going away. This is the honest limit: a kill (or a crash before the handler is installed) leaves
  only what was already flushed.
- **Rotation and bounds:** 2 MB per file, three older files kept, configurable on the Java side;
  `Clear logs` deletes only log files, the last-error record and crash records. The game data is
  never touched, and logging works with no permission at all because the files are in the app's own
  external files directory.

### The screen

`Settings -> Diagnostics` (`Diagnostics.java`, also a button on the setup screen, where a failed
install is the interesting case): state block (version, log size, entries accepted/dropped, last
report time, last error), the detailed-logging switch, then **View logs**, **Generate diagnostic
report** (live preview, then Save), **Save report as TXT** (SAF create-document, then the file is
reopened and checked for size and the report header before success is claimed), **Share report** (a
cache copy served by `DiagFileProvider` through the share sheet), **Open last saved report**,
**Clear logs** (confirmation dialog) and **View last error**. Every one of them performs its action;
no placeholder buttons.

`DiagReport` builds sections A-G: application information, install and file verification, graphics
and frame statistics, audio diagnostics, lifecycle, error history (warnings and errors separated
from information) and a summary of detected problems plus the last known state. Values that were not
measured say `unavailable` rather than being guessed.

### Verification actually run

- `javac --release 11 -Xlint:all` over every class with the generated `R`: clean, apart from the
  four pre-existing deprecation warnings.
- `android/build_apk.py` end to end with a placeholder `.so`: `aapt2` resolves the new strings and
  manifest entries, `d8` dexes all the diagnostics classes, `apksigner verify` accepts the APK, and
  `aapt2 dump xmltree` shows `Vt3App`, `Diagnostics`, `DiagFileProvider`
  (`net.vt3port.game.diagfiles`) and the unchanged single permission. The shell APK and key were
  deleted afterwards.
- NDK clang arm64-v8a compile of every changed native file: clean with `-Wall -Wextra`.
- `JNI_OnLoad`, `vt3_diag_jni_write` and `vt3_logc` are exported (`llvm-nm -D`) from a shared
  library built from the three new/changed TUs.
- **Host test, native** (`runtime/tests/diag_log_test.c`, gcc): 20,000 entries through the ring with
  every one delivered or counted as dropped, DEBUG gating, FATAL delivered under pressure, flush
  semantics, the metrics snapshot (frames, p50, max, GPU, counters) and the crash file's session
  markers. Passes.
- **Host test, Java** (`tools/diagtest/DiagHostTest.java`, plain `javac`/`java`, no Android): 31
  checks over rotation bounds, the tail and error readers, last-error persistence, unclean-session
  detection, every report section, no `null` leakage, and a report written to disk and reopened
  byte-identical. Passes.
- **Existing host regression** (`tests/selftest.c` over the shim, core and a stub audio backend):
  all groups pass, `PASS dsound mixer` included, exit 77 (unit checks passed, ADX skipped).

### Not verified, and it matters

No device or emulator ran any of this. Still owed on hardware: that the JNI hand-off actually
reaches `DiagLog` under NativeActivity, that the log survives a real kill and the next launch shows
the preserved last error, that the SAF save/open/share flow behaves with real document providers,
that a 2 MB rotation happens at the configured rate, that the metrics file is current while the game
runs, and that none of it disturbs audio or frame pacing. The report's sections are only as good as
the data the device gives them, and a section that reads `unavailable` before the renderer has ever
run is expected, not a bug.

## Canonical native engine build and the shipped APK (2026-12-02)

This is the first session that ran the published `vt3android` link line with the real translated game:
a single-`vt3.c` `-O2` build through `build.py`, packaged by `build_apk.py`, from commit `f7950f5`
(`Translate the touch editor and complete its pending localizations.`), on top of the Vulkan 1.0,
AAudio lifecycle, resolution and touch/localization commits.

### Inputs it was built from

| Input | Size | SHA-256 |
| --- | --- | --- |
| English v1.0.1 `VT3.exe` (unprotected) | 5,538,816 | `4bfcecc4abf16c505b18a5da958dc489ff4f906b221fef78aeb839f65918d69e` |
| `build/game/image.bin` (translated; the hash `build.py` enforces) | 8,400,896 | `52be3cda5edb9aa536394fed656e22270d688d74e86db8602fd39a7512fc80bf` |
| `build/shaders.pack` (569 shaders) | 5,217,428 | `cabcc90894906978dff7a79f75acac7d81ad0ec33b6cf7db71bd75aadfd593a6` |
| `build/game/vt3.c` (2,346,568 lines, 16,078 translated functions) | 103,471,334 | not recorded; regenerate from the exe |

`image.bin` hashed to the pinned `52be3cda…`, so `build.py` accepted the executable, and the shader
pack it produced is byte-identical to the one inside the reference APK (the 2026-11-28
`VT3-Android-0.3.0-debug-langids.apk`, `0b28a43f…`, whose engine is `030f1bf4…`).

### Exact commands

```sh
pip install pefile capstone                        # recomp.py and the shader scan only
python build.py inputs --exe VT3.exe                # -> build/game/{vt3.c,image.bin} + build/shaders.pack
python build.py android --game build/game --shaders build/shaders.pack
```

The second command is the whole engine build: `build.py` checks every tool first, configures CMake with
the NDK toolchain (`runtime/`, `-DANDROID_PLATFORM=android-29 -DANDROID_ABI=arm64-v8a`), compiles the
runtime and all 27 shim TUs plus the single translated `vt3.c` at `-O2 -g0`, links `libvt3android.so`,
strips it with `llvm-strip`, then runs `build_apk.py` (aapt2, javac, d8, the unshield installer library,
`zipalign -p 4`, `apksigner`). Reusing `build/game` and `build/shaders.pack` skips the translation, so no
copy of `VT3.exe` is needed to rebuild the engine or the APK from preserved inputs.

### Artifacts

| Artifact | Size | SHA-256 |
| --- | --- | --- |
| `build/android/libvt3android.so` | 14,835,600 | `dd95e31f6a1217604514219178b47596ba928567389c62608fc70b2c3e7bb12d` |
| `build/android/VT3-Android.apk` | 8,547,713 | `3001ea21685d814171633a955da91ed56ea60a23783926ab917bbe3ee20e0eb1` |

Library BuildID `94cefbcf73cf5023029931059cf2976bb24fd131`, 928 dynamic symbols, `.text` 13,061,208 bytes.
The APK is `net.vt3port.game` versionCode 3 / versionName 0.3.0, `arm64-v8a`, and its
`lib/arm64-v8a/libvt3android.so` is byte-identical to the library above (`cmp`), not to the reference
engine and not to the ThinLTO build.

### Toolchain pins (Linux x86-64, no root: everything user-space)

- NDK **30.0.16248370** (clang 21.0.0, `aarch64-linux-android29` sysroot), via `ANDROID_NDK_HOME`
- Android SDK: `cmdline-tools` 12.0 (build 11076708), `platform-tools` 37.0.3, `platforms;android-35`,
  `build-tools;36.1.0`, via `ANDROID_HOME`
- CMake **4.5.1** and Ninja **1.13.2** (pip wheels, `~/.local/bin`)
- Temurin JDK **21.0.13.1+2** (`JAVA_HOME`); `build_apk.py` runs `javac --release 11`
- `glslangValidator` **16.7.0** (Khronos release zip, `linux-x86_64`) for the SPIR-V pack
- Python **3.12.3**, `pefile` 2024.8.26, `capstone` 5.0.7
- host `cc` = gcc 13.3.0, used by the shader-pack helper tools and `tools/hosttests.sh`

### Memory: 5.5 GB for the one translation unit

The single `vt3.c` TU peaks at **5,484 MB RSS** in cc1, which is the 5.7 GB `runtime/CMakeLists.txt`
notes. A 4 GB sandbox cannot compile it at any optimisation level: `-O2` died at 3,007 MB, `-O1` at
2,793 MB, `-O1 -inline-threshold=0` at 2,561 MB and **`-O0` at 2,630 MB**, i.e. the front end exhausts
the cap before the optimiser runs. Build it on a machine with **8 GB or more**; the sandbox has no swap
and no way to add one without root.

### ThinLTO on a split TU: measured, and not shipped

The 4 GB detour partitioned `vt3.c` into 12 TUs (same prologue, same 16,078 prototypes, same function
bodies) and built them twice. Both link and both are equivalent C, and neither is the engine the project
builds:

| Build | Size | SHA-256 | dynsym | `.text` | `bl` |
| --- | --- | --- | --- | --- | --- |
| reference APK's engine (2026-11-28) | 14,828,432 | `030f1bf4…2c051c` | 923 | 13,056,384 | 34,675 |
| 12 TUs, `-O2`, no LTO | 14,454,352 | `86da5d47…ea63c8` | 921 | 12,639,352 | 13,120 |
| 12 TUs, bitcode + ThinLTO | 15,468,344 | `7245f3c3…c9cc7b3` | 921 | 13,667,248 | 21,145 |
| **canonical, one TU, `-O2`** | **14,835,600** | **`dd95e31f…7bb12d`** | 928 | 13,061,208 | 34,706 |

The canonical build lands **4,824 bytes of `.text`** and 31 instructions from the reference, and that gap
is the current commits' delta on an identical translation. That is why it is the one to ship.

ThinLTO is not a substitute: the split TUs were compiled to bitcode (`-O2 -g0 -fvisibility=hidden
-flto=thin`) and linked with `ld.lld … -plugin-opt=thinlto`, but lld runs the backends at
`-plugin-opt=O3` (it inherits `CMAKE_BUILD_TYPE=Release`), so it inlines far past `clang -O2`: +606 KB of
`.text` and call instructions cut from 34,706 to 21,145. Of the 3,875 translated functions called from a
different partition, 2,938 keep no `bl` to them in the ThinLTO library (they still exist only because
`vt3_fn_tab` pins an address for every function). The no-LTO split is the opposite failure: smaller and
slower, having lost exactly the cross-unit inlining it was split away from. Both split builds also needed
`-fvisibility=hidden` to keep the translated functions internal the way the generator's `static`
prototypes do; without it the export table grows from ~920 to 17,000 symbols.

### Verification actually run

- `zipalign -c -p 4` passes; `apksigner verify --print-certs` accepts the APK (`CN=vt3 port`).
- The library extracted from the finished APK is byte-identical to `build/android/libvt3android.so` and
  differs from both the reference engine and the ThinLTO build.
- `assets/shaders.pack` inside the APK is byte-identical to the reference APK's.
- `aapt2 dump badging`: `net.vt3port.game`, versionCode 3, `arm64-v8a`; ELF64 AArch64 library with
  `ANativeActivity_onCreate` and `JNI_OnLoad` exported.
- All eight CI-checked dex classes (`DiagCore`, `DiagLog`, `DiagReport`, `DiagInfo`, `DiagCrashHandler`,
  `DiagFileProvider`, `Diagnostics`, `Vt3App`) plus `VT3_Diagnostic_Report.txt` are in `classes.dex`.
- `tools/hosttests.sh`: **10/10 pass** (touch 121, touch-menu 860, quick-menu 233, thermal 16, frame 84,
  vkcaps 36, lifecycle 8, audio 84, streamaudio 37, streamsim 14). `tools/diagtest/DiagHostTest.java`:
  31 checks pass. Native `runtime/tests/diag_log_test.c` under gcc: passes.
- The change-bearing strings are in the shipped library: `requesting Vulkan 1.0`, `texture path:`,
  `native-bc`, `reopened after %u failed attempt`, `resuming a lost output`.
- `vt3selftest_android` compiles and links (not run: arm64 only, no device).

### Signing caveat for this APK

It is signed with a key **generated in that workspace** — certificate SHA-256
`9F6B09AD657D7178C981A01D527BE18B1C3960340A0CF50A03AC825E28F79807` (`CN=vt3 port`) — not the preserved
`6150E1F4…` identity, so it cannot install over a copy signed with the old key
(`INSTALL_FAILED_UPDATE_INCOMPATIBLE`). Restore `debug.keystore` from its private store before building
an APK meant to update an installed one, and do not delete `build/android/debug.keystore`.

### Not verified, and it matters

Nothing ran the game: no device, no emulator, and the arm64 self-test cannot execute on x86-64. Launch,
the Vulkan 1.0 request against a real Mali driver, the AAudio pause/reopen path, the resolution picker
and the touch/localization edits are compiled in, string-verified and unproven at runtime. The log lines
that settle each one on hardware are listed in `docs/TOUCH_CONTROLS.md` and in the diagnostics section
above.

### Device test plan: the four checkpoints, as logcat lines

None of this has run. These are the lines that settle each owed item on hardware, so the next session
with a device starts from a checklist instead of a hunch. Every line comes from logcat tag `vt3`
(`adb logcat -s vt3`), which is also the tag the Java `DiagLog` uses, so the app's own messages and the
engine's arrive together:

```sh
adb logcat -c && adb logcat -s vt3 > capture.log
```

Sample values (`1080x1920`, `Mali-G76`, attempt counts) are examples; the message text is verbatim from
`runtime/src/`.

**1. Launch, and Vulkan 1.0 on the real driver**

```
I/vt3: vulkan: loader API 1.1.0; requesting Vulkan 1.0
I/vt3: Mali-G76, API 1.0.0
I/vt3: vulkan: API loader 1.1.0, driver 1.0.0, requested 1.0
I/vt3: vulkan: driver features: ...
I/vt3: vulkan: BC formats: ...
I/vt3: vulkan: texture path: cpu-decode (...)
I/vt3: vulkan: swapchain 1080x1920, format 37, 3 images, present mode 1
```

Reads as: `requesting 1.0` followed by a device line whose API is 1.0.x, then a non-empty `texture
path:` and a `swapchain` line. `cpu-decode` is the correct outcome on a Mali part without BC formats,
not a failure; what would be a failure is the process dying before `texture path:`, or the instance
being refused on a 1.0 driver.

**2. AAudio across pause, and a genuinely lost output**

```
I/vt3: audio: 48000 Hz, 2 ch, S16 (AAudio), ring 48960 bytes (255 ms), burst 240 frames, ...
I/vt3: audio: output paused
...
I/vt3: audio: output resumed
```

and when the stream is lost rather than paused:

```
W/vt3: audio: resuming a lost output; the watchdog will reopen it
W/vt3: audio: reopening the output (attempt 1)
W/vt3: audio: reopen failed (1 so far); retrying in <n> ms
I/vt3: audio: output reopened after 1 failed attempt(s); 0 stale bytes dropped
```

Test: home button or screen lock for 30 s, return, ten times over. Pass is audio back after every cycle,
`reopened` after `reopening`, no permanently paused output, and no crash from a callback racing the
close. A repeat right after reopening is the callback bug this fix was for.

**3. The resolution picker**

The picker stores `override_res` and the settings row says *next match*, so this takes two launches.
First launch after choosing sets the markers and the profile reports what it resolved to:

```
I/vt3: VT3Profile: tier <name> preset <n> thermal <n> guard <n> -> fps 60 height 720 aniso 16 scale 100% shadows true wide true
I/vt3: settings: VT3_RENDER_HEIGHT=720
```

The window and swapchain stay panel-sized by design; the chosen height is the render target, so it
shows up as `render_w`/`render_h` in the metrics and as *Render resolution* in the report:

```
I/vt3: vulkan: swapchain 1080x1920, format 37, 3 images, present mode 1
```

The check that matters is persistence: relaunch a third time without touching the picker and the same
height must come back (a legacy `override_res` of 0 was migrated to 1080 so the frame is kept).

**4. Touch controls and the localized editor**

```
I/vt3: touch: no touch.cfg at <data root>/touch.cfg; using the shipped layout
I/vt3: touch: loaded <data root>/touch.cfg (layout 0, profile 0, unlocked)
I/vt3: touch: guest looks like a match (128 draws, 3 rally frames)
I/vt3: menu: on-screen controls on
I/vt3: touch: reloaded: on, layout 0, profile 0
```

`guest looks like a match` is what proves the menu/match detection drives the controls rather than
hiding them; a `menu` line while a match is on screen is the bug to chase, and `menu button pressed`
followed by `opening the touchscreen controls` is the round trip through the editor. The localization
half of this checkpoint is not a log line: open the editor in each shipped locale and confirm every
label comes from resources — no English leaking into a translated screen, no raw `%s`/`%1$s`
placeholder, and the layout and profile names still matching their ids.
