# Translating Immersive Flashlight VR

One file translates the mod's page in Mods Config, the in-world beam tuning screen and the mod's HUD messages:
`ImmersiveFlashlightVR_<language>.txt`.

The mod ships German (`de`), French (`fr`), Spanish (`es`), Italian (`it`), Polish (`pl`), Brazilian Portuguese
(`ptbr`), Russian (`ru`), Japanese (`ja`), Korean (`ko`), Simplified Chinese (`zhhans`) and Traditional Chinese (`cn`).
They are translated by machine, so a better wording of one is welcome: start from its file, as
`ImmersiveFlashlightVR_de.txt` for German, and keep its name.

## Make the File

1. Copy `ImmersiveFlashlightVR_en.txt`, which the mod installs in `Data\Interface\Translations`, to
   `ImmersiveFlashlightVR_<language>.txt`. `<language>` is your game's code for the language, as in its own
   `Fallout4_<language>.txt` there (`de`, `fr`, `ru`). For a language the mod ships, start from its file instead.
2. Change the text after each tab, and keep the key before it.
3. Keep `{}`: the mod puts a value there. `\n` is a line break.
4. The `config.` keys are the mod's page in Mods Config. Keep the `<font ...>` tags of a text that has them: they color
   its first words. A `config.label.` text is a short label that several rows share, as **Intensity** on each beam.
5. The `beam.` keys are the beam tuning screen, in capitals as it shows them, and the `notify.` keys the HUD messages.
6. The `f4cf.` keys at the end are words the mod's controls share with other mods, as the VR keyboard's.
7. Save it as UTF-8.

## Install and Test It

- Put it in `Data\Interface\Translations`, beside the English file. With a mod manager, make a mod of its own that has
  only `Interface\Translations\ImmersiveFlashlightVR_<language>.txt`, loaded after Immersive Flashlight VR so it wins
  over the file the mod ships for that language.
- The texts are in the language of Mods Config's menu: the game's, or the one picked under **Language** on the front
  page of **Mods Config FO4 VR**. A text your file lacks shows in English.
- To see an edit, pick another language there, Save, then pick yours again and Save: the file is read again, with no
  restart. The beam tuning screen shows it the next time it opens.
- The log says how many texts your file lacks: `Documents\My Games\Fallout4VR\F4SE\ImmersiveFlashlightVR.log`. Set
  **Log level** to **Debug**, in the **Developer** section of the mod's page in Mods Config, to have it list them.

## Share It

You may publish your translation as a mod of its own, with only the file. Contributions are welcome too: send it on
[GitHub](https://github.com/ArthurHub/F4VR-ImmersiveFlashlight/issues) or Nexus, and it ships with the mod.
