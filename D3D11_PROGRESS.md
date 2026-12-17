# D3D11 — suivi d'avancement

> Journal technique vivant du portage Direct3D 11 dans UnleashedRecomp et Plume.  
> Dernière mise à jour : 2026-12-17.  
> Branche de suivi : `d3d11/dxbc-cache-bounds-validation`.

## État global

**Progression indicative : 65 %.** Il s'agit d'une estimation d'ingénierie, pas d'une mesure automatisée ni d'une déclaration de complétude.

Le backend dispose d'une base D3D11 substantielle et de tests WARP hors écran. Il n'est pas encore validé comme backend complet pour le jeu : la swapchain HWND, l'exécution intégrale du jeu et un GPU physique restent à valider.

## Avancement par domaine

| Domaine | Estimation | État / réserve |
|---|---:|---|
| Architecture et intégration D3D11 | 85 % | Structure et branchement du backend avancés ; intégration complète du jeu non démontrée. |
| Ressources graphiques | 85 % | Buffers, textures et vues implémentés ; couverture exhaustive des formats et usages encore à vérifier. |
| Shaders DXBC et cache runtime | 90 % | Cache DXBC en mémoire, recherche par hash, validation des bornes et compilation SM5 testée en CI. Le chemin runtime complet doit encore être confirmé dans le jeu. |
| Pipeline graphique et layouts | 80 % | États/pipelines et invalidation au changement de layout testés sur WARP ; couverture de tous les états à compléter. |
| Bindings et descripteurs | 70 % | Remapping de certaines ressources testé ; audit du mapping réel des descripteurs et des samplers toujours requis. |
| Rendu, MSAA et profondeur | 70 % | Tests WARP couvrent readback, profondeur, MSAA remap et scissor ; d'autres cas d'intégration restent ouverts. |
| Tests automatisés Windows/WARP | 85 % | Workflow Windows et tests hors écran opérationnels ; ils ne remplacent pas les essais sur GPU physique. |
| Swapchain et présentation | 20 % | Création d'une swapchain HWND exploitable non validée sur le runner disponible. |
| Intégration complète UnleashedRecomp | 45 % | Plusieurs chemins runtime sont branchés ; exécution réelle du jeu non validée. |
| Validation sur GPU physique | 0 % | Aucun résultat confirmé à ce stade. |

## Réalisations confirmées

### UnleashedRecomp — cache DXBC

- Chargement et décompression du cache DXBC en mémoire.
- Recherche d'entrées par hash via `std::lower_bound`.
- Séparation des chemins DXBC, DXIL et SPIR-V.
- Validation des pointeurs, tailles et bornes avant création du shader.
- Générateur DXBC activé dans la configuration Windows.
- La génération XenosRecomp trie les entrées par hash, ce qui rend la recherche binaire cohérente avec le format généré.

Commit de validation des bornes :  
[`1d9d7057`](https://github.com/HakimDev-tech/UnleashedRecomp/commit/1d9d7057ae0c191b1eead15701588d385a80b1c3)

### UnleashedRecomp — compilation DXBC SM5

- Workflow dédié `.github/workflows/dxbc-sm5.yml`.
- Correction ciblée de la déclaration du tableau MSAA non borné pour le chemin DXBC D3D11 : le shader consomme la ressource remappée sur le slot physique t0.
- Fixture de validation sampler isolée afin de tester le mapping des samplers sans dépendre de l'indexation dynamique des textures.
- Réécriture des champs sampler vers leurs slots physiques dans le compilateur DXBC.

Commits pertinents :
- [`584678a9`](https://github.com/HakimDev-tech/UnleashedRecomp/commit/584678a91598c0f2247e44282464727fb293cf24) — activation de la validation DXBC liée au runtime.
- [`bfad6013`](https://github.com/HakimDev-tech/UnleashedRecomp/commit/bfad601376cba5bf953131f17dbb272fcb1967d5) — résolution DXBC de l'accès MSAA vers t0.
- [`57b0c19f`](https://github.com/HakimDev-tech/UnleashedRecomp/commit/57b0c19fbd711e5f5f02e0cd83804b27d09266e5) — résolution des champs sampler vers les slots littéraux.
- [`598a7cf3`](https://github.com/HakimDev-tech/UnleashedRecomp/commit/598a7cf3d80aadd6fb7ed3eb53190debfd1a5f04) — fixture sampler DXBC.
- [`c5567523`](https://github.com/HakimDev-tech/UnleashedRecomp/commit/c55675234691f3d274be9e2dda63ef4347f61d6e) — ancrage des réécritures sampler aux déclarations.

**CI DXBC observée :** le run [50056336035](https://github.com/HakimDev-tech/UnleashedRecomp/actions/runs/50056336035) est terminé avec succès sur le commit `c5567523`. Ce run ne correspond pas au HEAD actuel de la branche (`25c8e3c1)) ; la validation CI du HEAD actuel reste donc à confirmer.

### Plume — backend D3D11 et tests WARP

Tests hors écran confirmés dans le workflow Windows :
- création du device WARP et rendu ;
- readback de pixel via texture staging ;
- profondeur D32_FLOAT, écriture depth et comparaison LESS_EQUAL ;
- remapping d'une texture MSAA vers t0 et lecture shader ;
- clipping scissor ;
- dynamic depth bias et cache d'états rasterizer ;
- bascule de layout Game → ImGui → Game avec invalidation du pipeline actif.

Dernier commit Plume intégré comme sous-module :  
[`c91051ca`](https://github.com/HakimDev-tech/plume/commit/c91051ca1d65d845e40fdd649b4186e89295d010)

Workflow WARP confirmé : [run 50058345442](https://github.com/HakimDev-tech/plume/actions/runs/50058345442) — succès.

### Synchronisation du sous-module Plume

Le dépôt UnleashedRecomp référence Plume au commit `c91051ca1d65d845e40fdd649b4186e89295d010`.

Commit de synchronisation :  
[`25c8e3c1`](https://github.com/HakimDev-tech/UnleashedRecomp/commit/25c8e3c1abbcbd6f72b8b52bce47c1350ba2dcd9)

## Risques et points non validés

1. **Remapping MSAA dans le runtime UnleashedRecomp :** le shader DXBC utilise désormais le slot t0. Il faut vérifier que le chemin de resolve lie effectivement la texture source correcte à t0 au moment de l'appel.
2. **Réécriture des samplers :** auditer la transformation du compilateur pour garantir qu'elle cible précisément le champ déclaré et ne remplace pas des occurrences dans des commentaires, des noms voisins ou une portée incorrecte.
3. **Descripteurs :** vérifier les bindings SRV/UAV/samplers par stage, les changements de descriptor set et les collisions de slots.
4. **Couverture des ressources :** compléter les cas formats, vues, buffers, index/vertex buffers, constantes et transitions d'usage.
5. **Swapchain :** valider création HWND, resize, format, synchronisation et présentation.
6. **Validation finale :** build complet d'UnleashedRecomp, lancement du jeu et test sur GPU physique.

## Prochaines tâches — ordre de priorité

- [ ] Vérifier les runs CI déclenchés par le HEAD `25c8e3c1` et relancer/adapter les workflows si nécessaire.
- [ ] Auditer le chemin MSAA de bout en bout : sélection de la surface, descriptor set, binding t0 et dispatch/draw de resolve.
- [ ] Durcir et tester la réécriture des champs sampler dans `dxbc_shader_compiler.cpp`.
- [ ] Ajouter des tests WARP pour rebinding de descriptor sets, samplers, vertex/index buffers, formats de texture et blend state.
- [ ] Construire intégralement UnleashedRecomp avec le sous-module Plume synchronisé.
- [ ] Implémenter/valider la swapchain HWND et la présentation.
- [ ] Tester le rendu du jeu sur une machine Windows avec GPU physique et consigner les résultats.

## Historique des mises à jour

- **2026-12-17 — création du journal :** consolidation de l'état connu des branches UnleashedRecomp et Plume, des commits et des validations CI. Progression indicative initiale : 65 %.
