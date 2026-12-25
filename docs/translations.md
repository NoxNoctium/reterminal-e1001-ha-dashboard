# Translations

Every language is one text file in [`firmware/translations`](../firmware/translations), named by its code: `en.yaml`, `de.yaml`.
`language: de` in the user's configuration selects it. No program code has to be changed for a new language.

## Adding a language

1. Copy `en.yaml`, for example to `fr.yaml`, and translate the texts on the right of the colons. Leave out what you are not sure
   about: English fills the gaps.
2. Keep the `{words in braces}`. You can move them within the text.
3. Check the file: `uv run tests/translations.py`
4. Look at it: `uv run tests/screens.py --language fr` draws all pages into `tests/output`. Longer texts can run into each other,
   most likely in the four fields below the temperature, in the moon box and in the header.

Then set `language: fr`. A code without a file stops the installation with an error that names the missing file.

The files are plain lists of keys and texts, a format that translation platforms such as Weblate or Crowdin can also read.

## Limits

- The font has the letters of Western and Central European languages. Greek, Cyrillic and others need another `glyphsets` entry
  in `firmware/fonts.yaml` and a larger limit in `tests/translations.py`.
- There are two forms for numbers, `_one` and `_other`. Languages with more forms, such as Polish, need a wording that fits all.
- Times are shown with 24 hours, and units are metric.
- These do not follow the setting: weather warnings, names of rooms and devices, appointments and lists come as they are in Home
  Assistant. The names on the device page there are always English, because a changed name would create a new entity.
