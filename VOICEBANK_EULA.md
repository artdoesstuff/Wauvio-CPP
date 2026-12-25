# Wauvio Official Voicebank End-User License Agreement (EULA)

**IMPORTANT — SEPARATE LICENSING TERMS:**

The GNU General Public License v3.0 (`LICENSE`) included in this repository applies **only to the Wauvio C++ engine source code, libraries, documentation, and build tools**. **The repository's GPL-3.0 licensing terms do NOT apply to any voicebanks.**

All official Wauvio / Yune voicebanks — across **all voicebank formats and generations**, including `.wvc`, `.wvb`, `.mvc`, all voicebank files under `wauvio/vocal/yune-v2/voicebanks/*`, `wauvio/vocal/yune-v3/voicebanks/*`, and `wauvio/vocal/yune-v4/voicebanks/*`, and any future official Wauvio or Melovio voicebank formats, together with their associated character identities (*Yune*, *Akari*, *Itsuki*, *Koharu*, *Kyouka*, *Mio*, *Reiha*, *Yune-Old*, and any future official voices) (collectively, the **"Voicebanks"**) — are proprietary assets licensed exclusively under this End-User License Agreement (**"EULA"**).

By downloading, installing, accessing, modifying, or using any Voicebank, you agree to be bound by the terms of this EULA.

## 1. Ownership & Scope

All right, title, and interest in and to the Voicebanks — including their acoustic models, formant/spectral parameter sets, `WVB2` spectral residual banks, `.wvc`/`.mvc`/`.wvb` containers, and any other official voicebank formats — remain the exclusive property of the Licensor. The Voicebanks are licensed, not sold. This EULA governs **all** Voicebank formats and **all** Custom Derivative Voicebanks created under Section 4.

## 2. Commercial Audio Output Allowed (Individuals & Studios)

Subject to full compliance with this EULA (including Sections 3 and 5), **both individual solo creators and commercial studios, companies, or organizations** are granted a non-exclusive, **royalty-free** license to:

1. **Synthesize & Monetize Audio:** Render vocal audio using the Voicebanks through an Authorized Runtime (as defined in Section 5), and commercially sell, publish, stream, perform, license, broadcast, or otherwise monetize the resulting **finished audio works** (such as songs, albums, soundtracks, videos, games, and multimedia productions) without paying royalties.

2. **Retain Composition Ownership:** You retain full ownership of your original musical compositions, lyrics, arrangements, and finished audio mixes.

*Clarification:* Commercial permission covers finished creative/audio works, not the redistribution or sale of raw, isolated voicebank renders packaged as standalone vocal sample packs, sound-synthesis libraries, or training datasets.

## 3. Corporate & Organizational Restrictions

Companies, studios, and other organizations **may** use the Voicebanks internally and commercially release/profit from finished audio rendered through an **Authorized Runtime** (Section 5).

However, companies, studios, and organizations are **expressly prohibited** from using the Voicebanks (internally or externally) to:

1. **Extract, Analyze, or Repurpose Underlying Data:** Extract, scrape, analyze, decompile, reverse-engineer, or repurpose any Voicebank's underlying acoustic data, spectral frames, formant tables, or tuning parameters (whether for internal R&D, competing synthesis engines, or AI/ML pipelines).

2. **Run or Embed Outside Authorized Runtimes:** Load, execute, embed, or integrate any Voicebank inside any proprietary or custom internal tool, non-Wauvio engine, forked/modified Wauvio engine, or hosted cloud/SaaS service outside the Authorized Runtimes permitted in Section 5.

## 4. Derivative Works (Custom Voicebanks Only)

Users and contributors are permitted to modify or build upon the Voicebanks **strictly for the purpose of creating new, standalone custom voicebanks** (**"Custom Derivative Voicebanks"**), subject to all of the following conditions:

1. **Same Terms Apply:** Every Custom Derivative Voicebank must be governed by these exact same EULA terms — including the Official Runtime Lock-In (Section 5) and Corporate Restrictions (Section 3) — and any distribution of a Custom Derivative Voicebank must include a copy of this `VOICEBANK_EULA.md`.

2. **Clear Attribution & Naming:** Custom Derivative Voicebanks must be clearly labeled as unofficial/custom derivatives and must not be represented as official Licensor releases.

3. **No Non-Voicebank Extraction:** Modifying or building upon a Voicebank for any purpose other than creating a standalone custom voicebank is prohibited.

*Original Scratch-Built Voicebanks:* Standalone voicebanks created entirely from scratch without copying, modifying, or deriving from any official Voicebank data (even if authored or exported using `Wauvio-CPP` or `Melovio-Studio` tooling) are **not** governed by this EULA; their creators retain full ownership and may distribute them under any license they choose.

## 5. Official Runtime Lock-In & Authorized External Applications

All official Voicebanks — **and all Custom Derivative Voicebanks created under Section 4** — may **only** be loaded, executed, or rendered through an **Authorized Runtime**, defined as:

1. **Official Builds:** Official builds from the **`Wauvio-CPP`** and **`Melovio-Studio`** repositories; or

2. **Compliant External Applications Using Unmodified `Wauvio-CPP` as Sole Loader:** Third-party applications (such as external GUIs, DAWs, audio plugins, or CLI frontends) **strictly** when all of the following conditions are met:

   * **Unmodified Official Engine:** The application links to or invokes an **unmodified official release from the `Wauvio-CPP` repository** (no unauthorized forks, patched engine internals, or custom voicebank parsers) as the **sole** voicebank loader and vocal synthesis renderer, interacting only through Wauvio's public API.

   * **GPL-3.0 Compliance:** Any distribution of the external application complies fully with the GNU General Public License v3.0 governing `Wauvio-CPP`.

   * **No Direct Inspection or Extraction:** The external application does not independently parse, inspect, dump, expose, or extract raw voicebank parameters, formant tables, or spectral frames.

   * **User-Supplied Voicebanks Only (No Bundling):** The external application loads Voicebank files supplied by the end user at runtime and does **not** bundle, embed, or redistribute official Voicebanks without prior written permission from the Licensor.

   * **Local Execution Only (No Hosted Services):** The external application runs locally on the end user's machine and is **not** operated as a hosted web service, remote API, or cloud rendering backend without prior written permission from the Licensor.

Loading, executing, embedding, or rendering any Voicebank or Custom Derivative Voicebank inside unauthorized forks, third-party synthesis engines, custom parsers, hosted web services, or non-compliant internal tools is strictly prohibited without prior written permission from the Licensor.

## 6. General Restrictions

Regardless of individual or organizational status, you may not:

1. **AI / ML Training & Dataset Extraction:** Systematically render, scrape, or extract acoustic parameters or audio from any Voicebank to train, fine-tune, distill, or evaluate any artificial intelligence, machine learning, neural vocoder, singing voice conversion (SVC), text-to-speech (TTS), or competing voice model.

2. **Notice Removal:** Remove, obscure, or alter any copyright notices, attribution, or references to this EULA distributed with the Voicebanks.

3. **Unlawful or Misleading Use:** Use the Voicebanks for unlawful, fraudulent, or defamatory purposes, or to imply official endorsement by the Licensor.

## 7. No Warranty

THE VOICEBANKS ARE PROVIDED **"AS IS"** AND **"AS AVAILABLE"**, WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE, AND NON-INFRINGEMENT.

## 8. Limitation of Liability

TO THE MAXIMUM EXTENT PERMITTED BY APPLICABLE LAW, IN NO EVENT SHALL THE LICENSOR BE LIABLE FOR ANY INDIRECT, INCIDENTAL, SPECIAL, CONSEQUENTIAL, OR PUNITIVE DAMAGES, OR ANY LOSS OF PROFITS, DATA, OR GOODWILL, ARISING OUT OF OR RELATED TO YOUR USE OF OR INABILITY TO USE THE VOICEBANKS.

## 9. Termination & Severability

This license is effective until terminated. Your rights under this EULA terminate automatically without notice if you fail to comply with any of its terms. Upon termination, you must cease all use of the Voicebanks and delete all copies of the Voicebank files in your possession (finished audio works lawfully published prior to termination are not affected unless they violate Sections 3, 5, or 6). If any provision of this EULA is held unenforceable, the remaining provisions remain in full force and effect.