# Contribuer à Voltix

*[English version below](#contributing-to-voltix)*

Merci de votre intérêt ! Il n'est pas nécessaire de savoir programmer pour aider : signaler un bug ou corriger une traduction est déjà très utile.

En participant, vous acceptez le [code de conduite](CODE_OF_CONDUCT.md).

## Signaler un bug ou proposer une idée

1. Vérifiez que le sujet n'existe pas déjà dans les [tickets](https://github.com/Letyran015/Voltix/issues).
2. [Ouvrez un ticket](https://github.com/Letyran015/Voltix/issues/new/choose) et remplissez le formulaire.

Pour un problème de sécurité, n'ouvrez pas de ticket : suivez la [politique de sécurité](SECURITY.md).

Vous n'avez pas de compte GitHub ? Écrivez à **voltix.feedback@gmail.com**.

## Améliorer une traduction

Indiquez dans un ticket la langue, le texte affiché et le texte que vous proposez.

Les fichiers `Voltix_<langue>.ts`, `lib_i18n.h` et `emlab_i18n.h` sont générés : ne les modifiez pas à la main. Les traductions se trouvent dans les fichiers `tools_i18n_*.py`.

## Modifier le code

1. Pour un changement important, ouvrez d'abord un ticket afin d'en discuter.
2. Créez une copie du dépôt (*fork*), puis une branche.
3. Compilez Voltix en suivant la rubrique [Compilation](README.md#compilation) du README.
4. Testez votre modification dans l'application.
5. Ouvrez une *pull request* vers `main`. GitHub vérifie la compilation sous Windows, Linux et macOS.

Quelques règles :

- Une *pull request* traite un seul sujet.
- Suivez le style du code existant.
- Les textes affichés sont écrits en français dans le code et doivent pouvoir être traduits (`tr(...)` ou équivalent).
- Les dessins et symboles doivent être originaux ou libres de droits.

Vos contributions sont publiées sous la [licence MIT](LICENSE) du projet.

---

# Contributing to Voltix

Thank you for your interest! You do not need to be a programmer to help: reporting a bug or fixing a translation is already very useful.

By taking part, you agree to the [code of conduct](CODE_OF_CONDUCT.md#code-of-conduct).

## Reporting a bug or suggesting an idea

1. Check that it is not already listed in the [issues](https://github.com/Letyran015/Voltix/issues).
2. [Open an issue](https://github.com/Letyran015/Voltix/issues/new/choose) and fill in the form. French and English are both welcome.

For a security problem, do not open an issue: follow the [security policy](SECURITY.md#security-policy).

No GitHub account? Email **voltix.feedback@gmail.com**.

## Improving a translation

Open an issue with the language, the text shown and the text you suggest.

`Voltix_<language>.ts`, `lib_i18n.h` and `emlab_i18n.h` are generated files: do not edit them by hand. Translations are stored in the `tools_i18n_*.py` files.

## Changing the code

1. For a large change, open an issue first so it can be discussed.
2. Fork the repository and create a branch.
3. Build Voltix as described in the [README](README.md#compilation).
4. Test your change in the application.
5. Open a pull request against `main`. GitHub checks that it builds on Windows, Linux and macOS.

A few rules:

- One topic per pull request.
- Follow the style of the existing code.
- Displayed text is written in French in the code and must be translatable (`tr(...)` or equivalent).
- Drawings and symbols must be original or free to use.

Your contributions are published under the project's [MIT license](LICENSE).
