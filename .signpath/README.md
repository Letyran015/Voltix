# Signature de Voltix avec SignPath

Tant que la variable `SIGNPATH_ORGANIZATION_ID` n'existe pas sur GitHub, rien n'est signé et la compilation se fait comme avant.

## Une fois le projet accepté par SignPath Foundation

1. Dans SignPath, le projet doit avoir le slug `voltix` et être relié au dépôt GitHub (système de compilation « GitHub.com »).
2. Créer deux « artifact configurations », en collant le contenu des fichiers de `artifact-configurations/` :
   `programme` et `installateur`.
3. Vérifier que la règle de signature (« signing policy ») a le slug `release-signing`.
4. Sur GitHub, dans Settings > Secrets and variables > Actions :
   - onglet **Variables** : `SIGNPATH_ORGANIZATION_ID` = l'identifiant de l'organisation SignPath ;
   - onglet **Secrets** : `SIGNPATH_API_TOKEN` = le jeton SignPath d'un compte « submitter ». Ne jamais l'écrire dans un fichier.

## À chaque version

Pousser une étiquette `v…`, puis approuver **deux** demandes dans SignPath : d'abord `programme`, ensuite `installateur`.
La compilation attend chaque approbation au plus 2 h 30. Sans approbation, elle échoue et rien n'est publié.
