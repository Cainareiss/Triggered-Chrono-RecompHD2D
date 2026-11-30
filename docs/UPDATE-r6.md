# CT5 UPDATE-r6 — 2026-11-28

Native PS5 update for the existing PPSA28361 installation, based on MSU-CAM-r5.
The title ID, save format, preference paths and MSU roots are unchanged.
No ROM, PCM recordings, settings or user saves are included in the update.

## Changes and limits

- Save-state menu availability and resume discovery read the state header using
  fopen/fread, the same API as loading. The access/stat preflight no longer blocks
  readable saves on the native runtime. Slot labels show the saved frame and
  distinguish incomplete headers from missing/unreadable files. Existing states
  retain their format and ROM/ABI checks. The user's failing state was not
  supplied, so corruption or another device-specific load failure is not ruled out.
- Choosing a PS5 output resolution explicitly sets 3D scale to 100%. A saved
  1440p/4K choice with Auto scale now uses native scene pixels, bypassing the old
  automatic 1080-line cap. An explicitly lower manual scale remains respected at
  startup. Resolution changes require closing and reopening the game. The Video
  menu shows the actual drawable dimensions separately from the requested size;
  this is the rendering surface, not a measurement of negotiated HDMI timing.
- The interpreter now detects battle damage from consecutive WRAM snapshots.
  Precise recompiled patches still take priority. Healing, battle transitions,
  changed max HP/party and frame discontinuities do not create spurious impacts.
  The existing controller driver and intensity choices are retained. Physical
  DualSense motor behavior still needs console validation.
- Battles have an explicit scene classification. Color math no longer disables
  all HD effects in the 3D preset: combat uses the composited 2D frame with bloom
  and grading, without tilt/geometry/blur that would separate the combat layers.
  HUD pixels stay sharp. This is HD-2D post-processing, not 3D battle reconstruction.
- Every renderer frame resets pixel upload layout and unbinds a pixel-unpack
  buffer left by another GL consumer. A contaminated shared GL state can no
  longer reinterpret CPU pointers or texture rows. This failure mode is covered
  by a real GL readback regression; it is not yet confirmed as the cause of the
  user's unspecified texture artifacts. A screenshot and ct-recomp.log are
  needed if that symptom remains on the console.

## Verification

Local tests: savestate_file, rumble_interp, rumble, hid_deck, qol, settings,
music, music_no_dirent, hd2d_upload, cutscene_scene and scene3d passed.

- Synthetic save/write/read/restoration and continuation, plus invalid/missing
  headers; access is deliberately unavailable in that test.
- Interpreter damage/healing, load/transition reset and no duplicate patch pulses.
- Real offscreen desktop GL: contaminated unpack state gives identical output;
  combat with color math and >30% HUD keeps HD grading and exact HUD pixels.
- Existing MSU, controller, scene and configuration regressions.

Native title compilation/import convergence and SELF inspection are checked.
No physical PS5 gameplay, HDMI or DualSense validation was performed here.

## Updating without reinstalling (PT-BR)

Feche completamente o jogo. Nao desinstale e nao apague /data/ct-recomp.

- Instalacao por pasta: copie somente ATUALIZAR-PASTA/PPSA28361/eboot.bin sobre
  o eboot.bin da sua pasta instalada (normalmente /data/homebrew/PPSA28361/).
  Nao substitua a pasta inteira. O libc.prx e identico ao da r5 e nao precisa trocar.
- Instalacao por imagem: substitua somente PPSA28361.exfat ou PPSA28361.ffpfsc
  no mesmo local da imagem atual. Use o formato que ja usa, sem manter duas
  copias do mesmo ID nas pastas lidas pelo launcher.

O MSU, a ROM e os saves externos continuam onde estao. Se voce colocou dados
pessoais dentro de uma imagem customizada, retire-os antes de substituir a imagem.
Ao abrir, confira UPDATE-r6 no menu Sobre. Em Video, escolha 4K e reabra o jogo;
confira Saida efetiva. Em Visual, Escala de renderizacao 3D deve ficar em 100%
para pixels nativos. A escala pode ser reduzida depois para melhorar desempenho.

Se persistir: envie uma foto das texturas e o ct-recomp.log da execucao com erro.
Para falha de save state, inclua o .state afetado (sem precisar enviar a ROM).
