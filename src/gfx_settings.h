/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 theghostonline
 *
 * gfx_settings.h: the graphics settings of the PC version that RDR2 1.32 on PS4 still has, and
 * what each of our picture presets sets them to.
 *
 * The names and offsets in the game's settings node were published by fresnohernandez99
 * (ps4-lowres-patches, games/red-dead-redemption-2/NOTES.md). They were worked out from the
 * game's own list of settings, which tools/check_eboot.py reads again from your eboot.bin.
 * The presets are ours.
 *
 *   GFX(name, offset, type, lowest, highest, quality, ultra)
 *
 * name     as in the PC version's system.xml, and the key in settings.ini
 * type     L a level (0 low, 1 medium, 2 high, 3 ultra), I a number, B on or off, F a fraction
 * quality  "quality" preset: more work for the graphics chip, little extra memory
 * ultra    "ultra" preset, what 30 fps gets: everything at its highest, also what needs larger buffers, which
 *          room.h finds room for. A PS5 draws the full 4K picture with it in 23 to 27 of the 33 ms it has
 * KEEP     the preset leaves the game's own value
 *
 * ambientLightingQuality stops at 1, which the game picks on every PS4. Above that it keeps the shade around
 * buildings in a 64-bit buffer (0x15b58ba) that no PS4 ever used. That is the likely cause of the dark boxes on
 * the ground that 1.0.0 and 1.1.0 drew, with light in one of every four pixels: stripes, with the checkerboard.
 *
 * A preset only ever raises a setting. The game picks its own values for the console and the TV first,
 * and on a PS5 some of those are higher than ours. A value of the player's own is used as it is.
 *
 * Left out on purpose: the screen mode, scalingMode and checkerboardEnabled (the payload's
 * resolution settings do those together, one alone gives a small picture in the corner), msaa and
 * the graphics API. */
#define KEEP (-1.0f)

#define GFX_SETTINGS(GFX) \
    GFX(tessellation,                        0x168, L, 0, 3, 2, 3) \
    GFX(shadowQuality,                       0x16c, L, 0, 3, KEEP, 3) \
    GFX(farShadowQuality,                    0x170, L, 0, 3, 2, 3) \
    GFX(reflectionQuality,                   0x174, L, 0, 3, KEEP, 3) \
    GFX(mirrorQuality,                       0x178, L, 0, 3, KEEP, 3) \
    GFX(ssao,                                0x17c, L, 0, 3, 2, 3) \
    GFX(textureQuality,                      0x180, L, 0, 3, KEEP, KEEP) \
    GFX(particleQuality,                     0x184, L, 0, 3, 2, 3) \
    GFX(lightingQuality,                     0x190, L, 0, 3, 2, 3) \
    GFX(ambientLightingQuality,              0x194, L, 0, 1, KEEP, KEEP) \
    GFX(anisotropicFiltering,                0x198, I, 0, 16, 16, 16) \
    GFX(taa,                                 0x19c, L, 0, 2, KEEP, KEEP) \
    GFX(shadowSoftShadows,                   0x0b0, L, 0, 3, 2, 3) \
    GFX(motionBlur,                          0x0b4, B, 0, 1, KEEP, KEEP) \
    GFX(particleLightingQuality,             0x0bc, L, 0, 3, 1, 3) \
    GFX(waterRefractionQuality,              0x0cc, L, 0, 3, KEEP, 3) \
    GFX(waterReflectionQuality,              0x0d0, L, 0, 3, KEEP, 3) \
    GFX(waterSimulationQuality,              0x0d4, I, 0, 4, KEEP, 4) \
    GFX(waterLightingQuality,                0x0d8, L, 0, 3, 2, 3) \
    GFX(furDisplayQuality,                   0x0dc, L, 0, 3, 2, 2) \
    GFX(shadowGrassShadows,                  0x0e4, L, 0, 3, 1, 3) \
    GFX(shadowParticleShadows,               0x0e8, B, 0, 1, 1, 1) \
    GFX(shadowLongShadows,                   0x0ea, B, 0, 1, 1, 1) \
    GFX(worldHeightShadowQuality,            0x0ec, F, 0, 1, KEEP, KEEP) \
    GFX(directionalScreenSpaceShadowQuality, 0x0f0, F, 0, 1, KEEP, KEEP) \
    GFX(scatteringVolumeQuality,             0x0f8, L, 0, 3, KEEP, 3) \
    GFX(volumetricsRaymarchQuality,          0x0fc, L, 0, 3, 1, 3) \
    GFX(volumetricsLightingQuality,          0x100, L, 0, 3, 2, 3) \
    GFX(terrainShadowQuality,                0x108, L, 0, 3, 2, 3) \
    GFX(decalQuality,                        0x110, L, 0, 3, 2, 3) \
    GFX(snowGlints,                          0x130, B, 0, 1, 1, 1) \
    GFX(POMQuality,                          0x134, L, 0, 3, 2, 3) \
    GFX(lodScale,                            0x144, F, 0, 2, KEEP, 2.0f) \
    GFX(grassLod,                            0x148, F, 0, 5, 1.75f, 3.0f) \
    GFX(sharpenEnabled,                      0x154, B, 0, 1, KEEP, KEEP) \
    GFX(sharpenIntensity,                    0x158, F, 0, 5, KEEP, KEEP) \
    GFX(treeQuality,                         0x15c, L, 0, 3, 2, 3) \
    GFX(deepsurfaceQuality,                  0x160, L, 0, 3, 2, 3) \
    GFX(treeTessellationEnabled,             0x164, B, 0, 1, KEEP, 1)
