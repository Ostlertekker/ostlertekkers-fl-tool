# Drittanbieter-Software / Third-party software

OstlerTekkers FL Tool © OSTLERTEKKER. Das Programm nutzt folgende fremde Bausteine:

| Baustein | Wofür | Lizenz |
|---|---|---|
| **JUCE 8.0.18-security** (Raw Material Software) | Programmgerüst, Oberfläche, Audio, MIDI, Netzwerk | JUCE 8 Licence (Starter-Stufe, geschlossener Quellcode erlaubt; Umsatzgrenze beachten) – https://juce.com/legal/juce-8-licence/ |
| **Microsoft Edge WebView2** (Runtime + SDK) | Windows: Videos, GIFs, Links im Startbildschirm | Microsoft Software License Terms (weitergebbar) – https://developer.microsoft.com/microsoft-edge/webview2/ |
| **Inno Setup** | Windows-Installer | Inno Setup License – https://jrsoftware.org/files/is/license.txt |
| **Inter** (Schrift, Rasmus Andersson) | Schrift der Oberfläche (Apple-ähnlich, wie San Francisco) | SIL Open Font License 1.1 – Text unten |
| **Chart.js** (nur Admin-Dashboard im Browser, per CDN) | Diagramme der Download-Statistik | MIT – https://www.chartjs.org/ |
| **Cloudflare Workers + D1** | Download-Statistik und Problemberichte (Dienst, kein Code im Programm) | Cloudflare-Nutzungsbedingungen |
| **FL Studio MIDI Scripting API** (Image-Line) | Schnittstelle des NanoKonfig-Skripts | Teil von FL Studio |

Marken: FL Studio ist eine Marke von Image-Line. nanoKONTROL2 ist eine Marke von KORG.
Das Programm steht in keiner Verbindung zu Image-Line oder KORG.


---

## Inter – SIL Open Font License 1.1

```
Copyright (c) 2016 The Inter Project Authors (https://github.com/rsms/inter)

This Font Software is licensed under the SIL Open Font License, Version 1.1.
This license is copied below, and is also available with a FAQ at:
http://scripts.sil.org/OFL

-----------------------------------------------------------
SIL OPEN FONT LICENSE Version 1.1 - 26 February 2007
-----------------------------------------------------------

PREAMBLE
The goals of the Open Font License (OFL) are to stimulate worldwide
development of collaborative font projects, to support the font creation
efforts of academic and linguistic communities, and to provide a free and
open framework in which fonts may be shared and improved in partnership
with others.

The OFL allows the licensed fonts to be used, studied, modified and
redistributed freely as long as they are not sold by themselves. The
fonts, including any derivative works, can be bundled, embedded,
redistributed and/or sold with any software provided that any reserved
names are not used by derivative works. The fonts and derivatives,
however, cannot be released under any other type of license. The
requirement for fonts to remain under this license does not apply
to any document created using the fonts or their derivatives.

DEFINITIONS
"Font Software" refers to the set of files released by the Copyright
Holder(s) under this license and clearly marked as such. This may
include source files, build scripts and documentation.

"Reserved Font Name" refers to any names specified as such after the
copyright statement(s).

"Original Version" refers to the collection of Font Software components as
distributed by the Copyright Holder(s).

"Modified Version" refers to any derivative made by adding to, deleting,
or substituting -- in part or in whole -- any of the components of the
Original Version, by changing formats or by porting the Font Software to a
new environment.

"Author" refers to any designer, engineer, programmer, technical
writer or other person who contributed to the Font Software.

PERMISSION AND CONDITIONS
Permission is hereby granted, free of charge, to any person obtaining
a copy of the Font Software, to use, study, copy, merge, embed, modify,
redistribute, and sell modified and unmodified copies of the Font
Software, subject to the following conditions:

1) Neither the Font Software nor any of its individual components,
in Original or Modified Versions, may be sold by itself.

2) Original or Modified Versions of the Font Software may be bundled,
redistributed and/or sold with any software, provided that each copy
contains the above copyright notice and this license. These can be
included either as stand-alone text files, human-readable headers or
in the appropriate machine-readable metadata fields within text or
binary files as long as those fields can be easily viewed by the user.

3) No Modified Version of the Font Software may use the Reserved Font
Name(s) unless explicit written permission is granted by the corresponding
Copyright Holder. This restriction only applies to the primary font name as
presented to the users.

4) The name(s) of the Copyright Holder(s) or the Author(s) of the Font
Software shall not be used to promote, endorse or advertise any
Modified Version, except to acknowledge the contribution(s) of the
Copyright Holder(s) and the Author(s) or with their explicit written
permission.

5) The Font Software, modified or unmodified, in part or in whole,
must be distributed entirely under this license, and must not be
distributed under any other license. The requirement for fonts to
remain under this license does not apply to any document created
using the Font Software.

TERMINATION
This license becomes null and void if any of the above conditions are
not met.

DISCLAIMER
THE FONT SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO ANY WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT
OF COPYRIGHT, PATENT, TRADEMARK, OR OTHER RIGHT. IN NO EVENT SHALL THE
COPYRIGHT HOLDER BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
INCLUDING ANY GENERAL, SPECIAL, INDIRECT, INCIDENTAL, OR CONSEQUENTIAL
DAMAGES, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING
FROM, OUT OF THE USE OR INABILITY TO USE THE FONT SOFTWARE OR FROM
OTHER DEALINGS IN THE FONT SOFTWARE.
```

## Gerätefotos im KORG Custom Lab (Resources/korg/photos)

Die Fotos stammen von Wikimedia Commons und stehen unter der Lizenz
Creative Commons Namensnennung 2.0 (CC BY 2.0, https://creativecommons.org/licenses/by/2.0/).
Änderungen: zugeschnitten und verkleinert; beim electribe sampler zusätzlich nachgefärbt.

| Datei | Gerät | Urheber | Quelle |
|---|---|---|---|
| device_esx1.jpg | KORG Electribe SX (ESX-1) | Annie Roi | https://commons.wikimedia.org/wiki/File:Korg_Electribe_SX_(ESX-1).jpg |
| device_emx1.jpg | KORG Electribe MX (EMX-1) | Kirby Urner | https://commons.wikimedia.org/wiki/File:Korg_Electribe_MX.jpg |
| device_e2.jpg | KORG electribe (2014) | Pete Brown | https://commons.wikimedia.org/wiki/File:Korg_Electribe_EMX2_Music_Production_Station_%2B_ESX2_Sampler_Music_Production_Station,_along_with_Taktile_USB_Controller_Keyboard_-_2015_NAMM_Show.jpg |
| device_es2.jpg | electribe sampler (aus dem electribe-Foto, nachgefärbt) | Pete Brown | wie oben |

KORG, ELECTRIBE und die Modellnamen sind Marken der KORG Inc. Das FL Tool ist ein unabhängiges
Programm und steht in keiner Verbindung zu KORG.

## KORG Custom Lab – Boot-Name (ESX-1)
Der Aufbau der ESX-1-Systemdatei (Kennung, Prüfsumme, Lage des Start-Lauftexts) wurde aus der Dokumentation des
Community-Projekts Newtribe-SX (github.com/vxdy/NewTribe-SX, GPL-2.0) übernommen und an der KORG-Datei 1.02 nachgeprüft.
Es wurde kein Code aus Newtribe-SX übernommen. KORG und Electribe sind Marken der KORG Inc.

## KORG Custom Lab – Startbild electribe / electribe sampler
Die Lage des Startbilds im electribe sampler 2.02 ist im Community-Projekt Hacktribe (bangcorrupt/hacktribe) beschrieben;
für den electribe (Synth) 2.02 wurde sie an der KORG-Datei selbst ermittelt. Es wurde kein Code aus Hacktribe übernommen.

## Pixelschrift 5 x 8 (Display-Vorschau und Startbild)
Aus der Adafruit GFX Library (glcdfont.c):

Copyright (c) 2012 Adafruit Industries. All rights reserved.

Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
following conditions are met:
- Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
- Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following
  disclaimer in the documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

## KORG Custom Lab – Electribe Manager

Der Aufbau der ESX-1-Dateien stammt aus KORGs „ESX-1 MIDI Implementation“ und der Beschreibung im npm-Paket „electribe“
(lammas, MIT-Lizenz), der Aufbau der electribe-Dateien aus KORGs MIDI Implementation und öffentlichen Formatbeschreibungen
der Community. Alles wurde an echten Dateien nachgeprüft. Es wurde kein fremder Code übernommen, Werksdaten von KORG sind nicht enthalten.
