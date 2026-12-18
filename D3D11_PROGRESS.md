# D3D11 — suivi d'avancement

> Journal technique vivant du portage Direct3D 11 dans UnleashedRecomp et Plume.  
> Dernière mise à jour : 2026-12-18.  
> Branche de suivi : `d3d11/dxbc-cache-bounds-validation`.

## État global

**Progression indicative : 66 %.** Il s'agit d'une estimation d'ingénierie, pas d'une mesure automatisée ni d'une déclaration de complétude.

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

1. **Remapping MSAA dans le runtime UnleashedRecomp :** audit statique effectué et chemin confirmé dans les sources UnleashedRecomp + Plume au commit référencé. La vérification d'exécution intégrée au jeu reste à faire.
2. **Réécriture des samplers :** auditer la transformation du compilateur pour garantir qu'elle cible précisément le champ déclaré et ne remplace pas des occurrences dans des commentaires, des noms voisins ou une portée incorrecte.
3. **Descripteurs :** vérifier les bindings SRV/UAV/samplers par stage, les changements de descriptor set et les collisions de slots.
4. **Couverture des ressources :** compléter les cas formats, vues, buffers, index/vertex buffers, constantes et transitions d'usage.
5. **Swapchain :** valider création HWND, resize, format, synchronisation et présentation.
6. **Validation finale :** build complet d'UnleashedRecomp, lancement du jeu et test sur GPU physique.

## Prochaines tâches — ordre de priorité

- [ ] Vérifier les runs CI déclenchés par le HEAD `25c8e3c1` et relancer/adapter les workflows si nécessaire.
- [x] Auditer le chemin MSAA côté code : sélection de la surface, descriptor set, remapping du push constant et binding t0 confirmés. Reste à valider en exécution réelle dans le jeu.
- [ ] Durcir et tester la réécriture des champs sampler dans `dxbc_shader_compiler.cpp`.
- [ ] Ajouter des tests WARP pour rebinding de descriptor sets, samplers, vertex/index buffers, formats de texture et blend state.
- [ ] Construire intégralement UnleashedRecomp avec le sous-module Plume synchronisé.
- [ ] Implémenter/valider la swapchain HWND et la présentation.
- [ ] Tester le rendu du jeu sur une machine Windows avec GPU physique et consigner les résultats.

## Audit MSAA — résultat détaillé

Audit statique réalisé sur le HEAD de la branche UnleashedRecomp et le commit Plume référencé par son sous-module (`c91051ca1d65d845e40fdd649b4186e89295d010`).

1. `CreateSurface` alloue un `descriptorIndex` à la surface et inscrit son `textureHolder` dans `g_textureDescriptorSet` à cet index.
2. `ExecutePendingStretchRectCommands` sélectionne la surface source, choisit le pipeline MSAA selon le nombre d'échantillons, puis envoie `surface->descriptorIndex` comme push constant.
3. Le command list global a préalablement attaché `g_textureDescriptorSet` au set 0, avec les tables texture 3D, cube et sampler aux sets suivants.
4. Dans Plume, le chemin spécialisé de `D3D11CommandList::setGraphicsPushConstants` reconnaît le layout copy/resolve (4 descriptor sets, 3 root descriptors et push constant au binding 3).
5. Il valide l'index logique, récupère l'SRV de cette entrée dans le set 0, la lie explicitement à `t0` pour VS/GS/PS, puis remplace l'index du push constant par l'index physique `0` attendu par le DXBC.
6. Le shader DXBC compilé accède donc à `Texture2DMS[0]`, et cet index physique correspond bien à la SRV de la surface sélectionnée.

**Conclusion :** le raccordement descriptorIndex → SRV logique → slot physique t0 est cohérent dans le code audité. Aucun correctif de code n'est justifié par cet audit. Cela ne constitue pas une validation GPU en exécution du jeu : il reste à confirmer que le chemin de resolve est effectivement exercé et que le contenu résultant est correct sur Windows.

Sources auditées :
- [UnleashedRecomp — video.cpp](https://github.com/HakimDev-tech/UnleashedRecomp/blob/d3d11/dxbc-cache-bounds-validation/UnleashedRecomp/gpu/video.cpp)
- [Plume — plume_d3d11_command_queue.cpp](https://github.com/HakimDev-tech/plume/blob/c91051ca1d65d845e40fdd649b4186e89295d010/plume_d3d11_command_queue.cpp)

## Historique des mises à jour

- **2026-12-17 — audit MSAA :** confirmation statique du remapping descriptorIndex → SRV → t0 ; aucune correction nécessaire à ce stade. Validation en jeu et sur GPU physique toujours en attente.
- **2026-12-17 — création du journal :** consolidation de l'état connu des branches UnleashedRecomp et Plume, des commits et des validations CI. Progression indicative initiale : 65 %.


## Audit des samplers DXBC — 2026-12-17

### Modifications réalisées

- Remplacement de la réécriture globale par une analyse lexicale limitée au code HLSL après la déclaration du champ `packoffset`.
- Les commentaires de ligne, commentaires de bloc et chaînes entre guillemets sont ignorés par le scanner ; les identifiants sont traités comme des tokens complets, ce qui évite de modifier un identifiant plus long partageant le même préfixe.
- La correspondance des slots est exercée sur quatre champs : `s0` (c12.x → 0), `s5` (c13.y → 5), `s10` (c14.z → 10) et `s15` (c15.w → 15).
- La fixture transmet ces quatre champs à `sample2DWithSampler` et contient aussi un identifiant suffixé (`s0_SamplerDescriptorIndexExtra`) pour contrôler les frontières de token.
- Le workflow DXBC vérifie que les quatre arguments sont réécrits en littéraux physiques et que l'identifiant suffixé reste intact.

### Commits

- `d15c5486` — première tentative de durcissement lexical ; remplacée après détection d'un problème d'échappement.
- `979eadfc` — scanner lexical final, sans réécriture des commentaires/chaînes et avec frontières d'identifiants.
- `5cc674c9` — extension de la fixture aux slots multiples.
- `ee24bbf0` — ajout du cas d'identifiant suffixé.
- `f69a76b9` — assertions CI pour les slots 0, 5, 10 et 15 et l'identifiant suffixé.

### Validation

Les exécutions intermédiaires `d15c5486` et `5cc674c9` ont échoué pendant la compilation du compilateur C++, avant les étapes HLSL ; elles précèdent la correction finale. Le run [50060107783](https://github.com/HakimDev-tech/UnleashedRecomp/actions/runs/50060107783) sur `979eadfc` est terminé avec succès : le compilateur C++ et la compilation DXBC des shaders intégrés ainsi que la fixture multi-slots ont réussi. Les assertions supplémentaires du workflow (vérification explicite des arguments 0/5/10/15 et du token suffixé) ont ensuite été corrigées ; le run [50060362309](https://github.com/HakimDev-tech/UnleashedRecomp/actions/runs/50060362309) sur `0e67df39` est encore en cours.

**État :** correctif et tests étendus poussés sur la branche ; validation Windows/FXC en attente.

- **2026-12-17 — samplers DXBC :** scanner lexical durci, fixture multi-slots (0/5/10/15), contrôle d'identifiant suffixé et assertions CI. Compilation DXBC validée sur `979eadfc` ; assertions CI du dernier workflow encore en attente sur `0e67df39`.


## Plume — validation du binding des 16 samplers — 2026-12-17

### Audit du chemin runtime

- `D3D11DescriptorSet::setSampler` stocke chaque objet `ID3D11SamplerState` dans l'entrée logique correspondante.
- `setGraphicsDescriptorSet` conserve le descriptor set bindless ; la résolution physique est réalisée au binding du root descriptor.
- Le chemin général `setGraphicsRootDescriptor` lit les 16 indices sampler de `SharedConstants`, vérifie que chaque entrée est assignée, lie les samplers aux slots physiques 0–15 pour VS/GS/PS et réécrit les indices en 0–15.
- Le test antérieur ne contrôlait qu'un sampler logique ; il ne prouvait pas le contenu réel des slots.

### Test ajouté dans Plume

- Création de deux tables de samplers bindless, avec 16 objets sampler distincts chacune.
- Affectation des samplers logiques à deux plages d'indices distinctes (100–115 et 200–215).
- Rebinding de la seconde table avant le remapping de `SharedConstants`.
- Revalidation du remapping complet juste avant l'exécution du test, après le scénario gamma utilisant un constant buffer compact.
- Inspection des objets réellement liés sur le contexte immédiat via `VSGetSamplers`, `GSGetSamplers` et `PSGetSamplers`, pour les 16 slots ; comparaison des pointeurs COM avec les 16 objets attendus de la table remplacée.
- Le scénario ImGui conserve un sampler valide à l'entrée zéro, nécessaire à son binding direct sur s0.

### Commits Plume

- `477fc9f4` — première version du test 16 slots et rebinding.
- `c6a2a2c0` — vérification des trois stages graphiques.
- `223bd2d3` — maintien de l'entrée zéro requise par le layout ImGui.
- `ffe4d06f` — entrée zéro alignée sur l'objet sampler de remplacement.
- `d503e393` — remapping complet réappliqué avant les assertions finales WARP.

### Validation

Le run `50060944425` sur `477fc9f4` a échoué pendant le smoke test : le layout ImGui exigeait un sampler initialisé à l'entrée zéro. Ce défaut a été corrigé dans les commits suivants. Le run `50061205971` sur `d503e393` était en cours lors de la mise à jour ; la validation WARP du nouveau test n'est pas encore confirmée.

- **CI DXBC finale :** run [50060362309](https://github.com/HakimDev-tech/UnleashedRecomp/actions/runs/50060362309) sur `0e67df39` terminé avec succès. Les assertions du workflow vérifiant les arguments de sampling aux slots 0, 5, 10 et 15 ainsi que la préservation de l'identifiant suffixé sont validées.


## Mise à jour Plume — 2026-12-17

### Synchronisation du backend D3D11

Le sous-module `thirdparty/plume` est mis à jour de `c91051ca1d65d845e40fdd649b4186e89295d010` vers `53b18591ba3501ef08665329b760f6409a3fe965`.

Ce commit contient la sérialisation du couple wait/signal de `acquireTexture()` sur le contexte immédiat D3D11 ainsi que le correctif du test sampler qui ne doit pas inspecter l'état résiduel du contexte immédiat après `ExecuteCommandList(..., FALSE)`.

Le workflow Plume [50064532158](https://github.com/HakimDev-tech/plume/actions/runs/50064532158) a réussi : configuration, compilation MSVC et smoke test WARP hors écran.

### Limite DXGI confirmée

Les logs du workflow indiquent explicitement : `DXGI swapchain smoke skipped: this Windows runner has no usable HWND swapchain session.`

La création HWND, `Present()` et `ResizeBuffers()` ne sont donc pas considérés comme validés. Le code compile, mais une validation dans un environnement Windows doté d'une session de fenêtre utilisable reste nécessaire.

### Réserve sur les 16 samplers

Le chemin de remapping traite et lie les 16 entrées logiques pendant l'enregistrement du command list. Le test WARP valide le chemin de remapping et le rendu MSAA, mais le shader de rendu utilisé ne consomme pas individuellement les 16 samplers. La preuve fonctionnelle de chaque slot physique reste ouverte ; aucune inspection du contexte immédiat après exécution différée ne doit être réintroduite.

- **2026-12-17 — Plume synchronisé :** sous-module déplacé vers `53b18591`, CI Plume verte. Swapchain HWND non exécutée sur le runner ; validation de consommation shader des 16 slots encore à renforcer.


### Pipeline d'intégration Windows — 2026-12-17

- Ajout de `.github/workflows/d3d11-windows-integration.yml`.
- Le workflow cible la branche `d3d11/dxbc-cache-bounds-validation`, compile le preset `x64-Clang-Release`, récupère les ressources privées via les secrets GitHub existants, puis produit une archive ZIP et un artefact Actions.
- Le workflow a été ajouté dans le commit `66431cd1`.
- **Statut :** le fichier est présent sur la branche. Aucun run associé au commit n'est encore retourné par l'API Actions ; la compilation complète et l'artefact ne sont donc pas validés à ce stade.


### Premier build complet — blocage de ressources privées (2026-12-17)

- Le workflow Windows x64 est bien déclenché : run [50065465296](https://github.com/HakimDev-tech/UnleashedRecomp/actions/runs/50065465296).
- Ce premier run s'est arrêté à `Checkout private game assets` avec `Input required and not supplied: token`. Aucune configuration CMake ni compilation n'a commencé.
- Le projet génère des sources à partir de `UnleashedRecompLib/private/default.xex`, `default.xexp` et `shader.ar`. Ces ressources ne sont pas versionnées dans le dépôt public et ne doivent pas y être ajoutées.
- Le workflow attend les secrets de dépôt `ASSET_REPO` et `ASSET_REPO_TOKEN`, comme le workflow de validation existant.
- Une seconde exécution a été déclenchée après ajout du chemin de suivi au filtre du workflow : run [50065953253](https://github.com/HakimDev-tech/UnleashedRecomp/actions/runs/50065953253). Au dernier contrôle, le checkout du dépôt et de ses sous-modules était encore en cours ; le checkout des ressources privées n'avait pas commencé.
- **Statut build complet : bloqué en attente de configuration des secrets GitHub.** Pas de compilation ni d'archive ZIP validées à ce stade.

### Diagnostic DXBC et relance intégration — 2026-12-17

- Le build complet run `50086665009` a exposé un HLSL généré contenant les caractères littéraux `\\n` après le cbuffer. Correction dans XenosRecomp : émission de véritables retours à la ligne (commit `53708b0`), puis mise à jour du gitlink dans UnleashedRecomp (commit `d6b8488`).
- Le run DXBC `50089145763` a compilé les shaders intégrés jusqu'au bout, puis échoué sur une assertion sampler exécutée après compilation de la fixture de tableaux, laquelle remplaçait le fichier HLSL prétraité.
- Correction du workflow `.github/workflows/dxbc-sm5.yml` : les assertions sampler lisent désormais leur propre sortie immédiatement après compilation, et la fixture tableaux est vérifiée séparément. Commit `8028b99`.
- Nouveau run DXBC `50090128290` : checkout et configuration du générateur terminés ; compilation de XenosRecomp en cours au dernier contrôle.
- Run d'intégration complet `50089145327` : accès aux ressources privées et préparation de l'environnement réussis ; étape Configure Release encore en cours. Aucun build final ni ZIP validé.
- **Prochaine validation :** obtenir le succès du run DXBC `50090128290`, puis relancer/valider l'intégration complète sur le dernier commit. Le run complet précédent ne contient pas le correctif du workflow DXBC.

### Validation DXBC SM5 — correctif des heaps de textures — 2026-12-17

- Commit XenosRecomp `2896067` : dispatch explicite sur indices littéraux pour les heaps texture 2D/3D/Cube, et helpers de fetch/dimensions.
- Commit UnleashedRecomp `5990b37` : mise à jour du sous-module.
- Commit XenosRecomp `d7ad1da` puis UnleashedRecomp `78a8588` : restriction du dispatch littéral au chemin `XENOS_RECOMP_DXBC`; les chemins DXIL/SPIR-V conservent l'indexation dynamique.
- Workflow DXBC run `50091238208` terminé avec succès : compilateur SM5, générateur XenosRecomp, compilation de tous les shaders intégrés, assertions et fixtures.
- Artifact `dxbc-sm5-diagnostics` téléchargé et inspecté : aucune erreur FXC dans le journal. Avertissements connus (pragma once, pow sur valeurs négatives, modulus entier, analyse d'initialisation) restent à évaluer séparément.
- Build Windows x64 complet run `50091238323` : checkout des sous-modules, accès aux assets privés, configuration MSVC/LLVM et préparation des ressources réussis ; étape Configure Release encore en cours au dernier contrôle. Aucun exécutable/ZIP validé à ce stade.

### Correctif matrice de projection DXBC — 2026-12-17

- Build complet run `50091238323` : échec FXC confirmé sur les accès `g_MtxProjection(0..3)`, tableau HLSL déclaré comme variable et non comme fonction.
- XenosRecomp commit `2a64626` : émission conditionnelle de la matrice de projection ; SPIR-V conserve les accès via helper `g_MtxProjection(index)`, DXBC SM5 utilise les accès HLSL explicites `g_MtxProjection[index]`.
- UnleashedRecomp commit `928b9ee` : gitlink `tools/XenosRecomp` mis à jour vers `2a64626`.
- À valider par les workflows DXBC SM5 et build Windows x64 avant de considérer ce correctif comme acquis.


### Correctif helpers de tableaux de constantes DXBC — 2026-12-17

- Les trois builds Windows x64 des runs `50114918340`, `50114981016` et `50115014935` ont échoué pendant la compilation HLSL FXC dans `shader_cache.cpp`.
- Erreurs observées : `g_aLightField` et `mrgTexcoordIndex` étaient appelés comme des fonctions alors que FXC les voit comme des tableaux cbuffer. La compilation dédiée DXBC SM5 avait réussi, mais ne couvrait pas ces accès de shaders générés en jeu.
- Diagnostic : la branche du sous-module XenosRecomp référencée par le build contenait encore des macros function-like portant le même nom que les variables de tableau. Le correctif antérieur de noms uniques n'était pas présent dans la lignée du commit du sous-module effectivement utilisé.
- XenosRecomp commit `ec969196ea08254023f116fdcc15cff93bf05536` : accès par helpers uniques `XenosRecomp_ConstantAt_<nom>` pour les tableaux de constantes, avec fonctions HLSL au lieu de macros portant le nom des variables, pour les chemins SPIR-V et DXBC.
- UnleashedRecomp commit `01d8c72761516997a2592d7ad4b8f2a8075fe0c4` : gitlink `tools/XenosRecomp` mis à jour vers ce correctif sur la branche de travail.
- Nouveaux runs déclenchés : DXBC SM5 `50125248304` et build Windows x64 `50125248301`. Statut initial : queued ; résultat non encore validé.
- Le build complet ne doit pas être déclaré réussi avant compilation C++ complète, packaging ZIP et inspection de l'absence des assets privés dans l'archive.


### Diagnostic crash XenosRecomp — 2026-12-17

- Build Windows run `50125293041` a échoué pendant l'exécution de `XenosRecomp.exe`, après la génération PPC, avec le code Windows `0xC0000409`. Ce code seul ne permet pas d'identifier la cause exacte.
- Le code source comportait une assertion immédiate `assert(spirv != nullptr)` après compilation DXC, ainsi qu'un arrêt immédiat si la compilation DXBC échouait. Ces chemins pouvaient masquer le shader et la raison exacte de l'échec.
- XenosRecomp commit `144372c992b55750ed143da6e6120218d4e04b3e` : remplace ces arrêts non diagnostiqués par un message contenant le hash du shader, exporte le HLSL fautif via `XENOS_RECOMP_DUMP_DXBC_HLSL` et retourne un code d'erreur contrôlé. Le diagnostic couvre les échecs SPIR-V et DXBC.
- UnleashedRecomp commit `e07b9aeb660aa17833a7249a16593f61403e9162` : gitlink `tools/XenosRecomp` mis à jour vers ce commit.
- Run `50127113603` utilise encore le générateur précédent ; au dernier contrôle il compilait l'application et n'avait pas encore rendu de résultat.
- **À valider :** le prochain build doit fournir le hash du shader, le diagnostic du compilateur et l'artefact HLSL si un shader échoue. Le code de sortie 0 est nécessaire mais pas suffisant ; le build complet et le ZIP restent à valider.


### Correction complémentaire matrice projection — 2026-12-17

- Le journal du run `50127113603` a également révélé que le correctif du nommage des helpers de tableaux avait laissé un ancien appel `g_MtxProjection(index)` dans la construction de la matrice SPIR-V.
- Après renommage des helpers en `XenosRecomp_ConstantAt_<nom>`, cet appel n'était plus valide. La génération DXIL/SPIR-V pouvait donc échouer avant la compilation DXBC.
- XenosRecomp commit `6bca978f2c83c06f63d219ba1d45d62caf79b79e` : l'initialisation de `mtxProjection` utilise désormais `XenosRecomp_ConstantAt_g_MtxProjection(index)`. Le chemin DXBC conserve les accès tableau HLSL `g_MtxProjection[index]`.
- UnleashedRecomp commit `ba1e7b9bf1e1065850d34053ffc350edb33d0b4a` : gitlink mis à jour vers le correctif.
- **À valider :** génération SPIR-V/DXIL, puis DXBC réel du jeu. Les builds lancés sur le commit précédent ne contiennent pas cette correction.


### Mise à jour du workflow Windows et état CI — 2026-12-18

- Le build Windows x64 précédent (run [50141368719](https://github.com/HakimDev-tech/UnleashedRecomp/actions/runs/50141368719), commit `3a8f6b2e`) a été terminé avec la conclusion `cancelled`. Les étapes checkout, préparation des assets privés, configuration MSVC/LLVM et CMake avaient réussi ; l'étape de compilation était encore en cours au moment de l'annulation. Aucun exécutable ni ZIP n'a été produit.
- Le workflow DXBC SM5 associé (run [50141368537](https://github.com/HakimDev-tech/UnleashedRecomp/actions/runs/50141368537)) a réussi. L'artefact de diagnostic indiquait `errors: []` pour les shaders intégrés et les fixtures. Cette réussite ne valide pas encore l'ensemble des shaders issus des assets réels du jeu.
- Commit `e353a030` : ajout d'un timeout de 120 minutes, d'un groupe de concurrence par branche, d'un heartbeat de compilation et de la sauvegarde des journaux stdout/stderr.
- Commit `47bace32` : durcissement du suivi des logs. Une lecture temporairement impossible pendant que le processus écrit dans le fichier est maintenant traitée comme un avertissement, sans interrompre prématurément la compilation.
- Le workflow a été relu après ce dernier commit. Aucun run n'est associé au commit `47bace328adaf57fa4fcdded6f378ef3b4557a41` ; les diagnostics modifiés ne sont donc pas encore validés en exécution. Une exécution manuelle via l'onglet Actions est nécessaire.
- **État actuel :** le générateur DXBC SM5 a une validation CI réussie ; le build complet Windows x64, le packaging ZIP, la swapchain HWND et le test sur GPU physique restent non validés.


### Raccordement du backend D3D11 au sélecteur runtime — 2026-12-18

- L'audit de `Video::CreateHostDevice()` a révélé un défaut bloquant : `GraphicsBackend::D3D11`, la factory `CreateD3D11InterfaceWrapper()` et la sélection des shaders DXBC existaient, mais la factory D3D11 n'était jamais ajoutée à `interfaceFunctions`. Le jeu ne pouvait donc pas initialiser ce backend par le chemin normal.
- Ajout de `EGraphicsAPI::D3D11` dans la configuration, avec son mapping sérialisé, uniquement lorsque `UNLEASHED_RECOMP_D3D11_BUILTIN_SHADERS` est activé.
- Le sélecteur runtime tente désormais D3D11 en premier lorsque `GraphicsAPI = D3D11`, puis D3D12 et Vulkan en fallback. Sous Wine, le fallback D3D12 est évité ; Vulkan reste disponible.
- Le backend réellement initialisé met à jour `g_graphicsBackend`, ce qui active le chemin DXBC/cache et l'affichage de diagnostic correspondant.
- Commits :
  - `4b594516` — déclaration de l'option D3D11 dans `EGraphicsAPI`.
  - `d639826b` — mapping de configuration D3D11.
  - `e246866b` — raccordement de la factory D3D11 au sélecteur runtime.
  - `9911e767` — correction des branches conditionnelles pour les builds sans D3D12.
  - `73d84d9e` — respect de la sélection D3D11 sous Wine et ordre de fallback adapté.
- **Validation :** audit statique des branches de compilation et des appels `IsD3D11Backend()` effectué. Le build Windows complet n'a pas encore compilé ces changements ; ce raccordement reste donc à confirmer par CI.

### Révision du sous-module Plume — 2026-12-18

- Le gitlink Plume actuellement référencé par UnleashedRecomp est `a9b7b870f6ac596c2b48e78bc8f9c62f7dfa5049`, qui inclut la tentative de création DXGI sans tearing flags lorsque les modes initiaux sont rejetés.
- Le workflow Windows/WARP Plume [50082553410](https://github.com/HakimDev-tech/plume/actions/runs/50082553410) est terminé avec succès sur ce commit.
- Cette réussite valide la compilation et les tests hors écran ; le test HWND reste conditionnel et peut être ignoré si le runner ne dispose pas d'une session de fenêtre utilisable.
- **État global inchangé : 66 %.** Le nouveau raccordement D3D11, le build complet, le ZIP, la présentation HWND et le test sur GPU physique ne sont pas encore validés.


### Garde de configuration du backend D3D11 — 2026-12-18

- Un second audit a relevé que les shaders intégrés DXBC sont compilés sur Windows, mais que le cache DXBC des shaders du jeu dépend de `XENOS_RECOMP_DXBC`.
- Le choix D3D11 ne doit donc pas être exposé uniquement parce que les shaders intégrés sont disponibles : sans `UNLEASHED_RECOMP_DXBC_CACHE`, le runtime ne disposerait pas du cache DXBC des shaders recompilés.
- Les entrées `EGraphicsAPI::D3D11` et toutes les branches de sélection runtime sont maintenant conditionnées par `UNLEASHED_RECOMP_DXBC_CACHE`, défini uniquement lorsque `WIN32 AND XENOS_RECOMP_DXBC`.
- Les includes et shaders intégrés D3D11 restent sous `UNLEASHED_RECOMP_D3D11_BUILTIN_SHADERS`, car ils relèvent de la compilation des shaders système et non de la disponibilité du cache des shaders du jeu.
- Commits : `8a2351f6` (enum), `041705f1` (mapping), `0acc0488` (sélection runtime).
- **Validation :** cohérence des gardes vérifiée dans les fichiers CMake, configuration et runtime. Compilation Windows de cette correction encore en attente.


### Compatibilité Shader Model 5.0 — niveau de fonctionnalité D3D11 — 2026-12-18

- Audit du device Plume : `D3D11DeviceContext::create()` acceptait auparavant les feature levels 10_0 et 10_1. Or le runtime utilise des shaders DXBC SM5, qui exigent le feature level 11_0.
- Un GPU 10.x aurait donc pu créer le device, puis échouer plus tard lors de la création des shaders. La sélection d'adapter ne devait pas considérer ce device comme compatible.
- Plume limite désormais la création aux feature levels 11_1 et 11_0 et renvoie un diagnostic explicite si le niveau requis n'est pas atteint.
- Commit Plume : `5be47a25d4aa288717dbababc7740a6c575ca448`.
- Le sous-module `thirdparty/plume` d'UnleashedRecomp est épinglé sur ce commit via le commit UnleashedRecomp `95f1d636d32af4c407be17ec716ee17fd3c2deb4`.
- CI Plume : [run 50284538151](https://github.com/HakimDev-tech/plume/actions/runs/50284538151), terminé avec succès : configuration, compilation et smoke test WARP réussis.
- CI intégration Windows UnleashedRecomp : le run [50284625747](https://github.com/HakimDev-tech/UnleashedRecomp/actions/runs/50284625747) a été annulé lors de la mise à jour du sous-module. Le run courant est [50284768465](https://github.com/HakimDev-tech/UnleashedRecomp/actions/runs/50284768465), en checkout des sous-modules au dernier contrôle.
- Le filtre de chemins du workflow Windows ne déclenche désormais plus de build coûteux pour une simple modification de `D3D11_PROGRESS.md`.
- **Progression globale maintenue à 66 %.** Les nouveaux correctifs n'ont pas encore été validés par le build complet UnleashedRecomp.


### Compatibilité des configurations DXBC désactivées — 2026-12-18

- Une référence à `EGraphicsAPI::D3D11` restait présente dans la condition de détection Wine même lorsque `UNLEASHED_RECOMP_DXBC_CACHE` était absent. Les builds Windows avec D3D12 mais sans cache DXBC auraient donc échoué à la compilation.
- La condition est maintenant séparée par préprocesseur : le symbole D3D11 n'est référencé que lorsque le cache DXBC est activé.
- Commit : `b8571cb3bfa4e5e7afce38f155dfce0c9b873e2f`.
- Deux workflows sont déclenchés sur ce commit : DXBC SM5 [run 50284768492](https://github.com/HakimDev-tech/UnleashedRecomp/actions/runs/50284768492) et intégration Windows [run 50284768465](https://github.com/HakimDev-tech/UnleashedRecomp/actions/runs/50284768465). Tous deux sont encore en cours au dernier contrôle.
- Le workflow d'intégration n'est plus déclenché par les seules modifications du journal de progression.


### Sélection de D3D11 après livraison du build

Le réglage `GraphicsAPI` est défini dans la catégorie `Video` du fichier de configuration. Il n'est pas actuellement affiché dans le menu Options. Pour sélectionner explicitement le backend dans une build qui inclut le cache DXBC, la configuration devra contenir :

```toml
[Video]
GraphicsAPI = "D3D11"
```

Le sélecteur essaiera alors D3D11 en premier. Si la création du device échoue, il tentera les backends de secours disponibles. La sélection effective doit être confirmée par le diagnostic runtime ; la valeur demandée dans le fichier ne garantit pas à elle seule que D3D11 a été initialisé.


### Résultat détaillé du smoke test Plume — swapchain HWND — 2026-12-18

- Le run Plume [50284538151](https://github.com/HakimDev-tech/plume/actions/runs/50284538151) est globalement vert : compilation de Plume et exécution du smoke test WARP hors écran réussies.
- Le test a bien tenté la création d'une swapchain HWND. La création DXGI a répondu avec succès, mais la récupération du deuxième buffer a échoué avec `DXGI_ERROR_INVALID_CALL (0x887A0001)`, y compris après le retry sans tearing.
- Le test marque volontairement ce cas comme `skipped` lorsque le runner ne fournit pas une session HWND utilisable ; le succès global du workflow **ne valide donc pas** la présentation DXGI.
- Le message de diagnostic actuel rapporte `HRESULT=0x00000000` pour le retry alors que l'échec réel survient ensuite pendant `GetBuffer(1)`. Ce diagnostic est trompeur et devra être amélioré.
- **État swapchain :** création HWND, acquisition de tous les backbuffers, `Present()` et `ResizeBuffers()` toujours non validés. Une session Windows interactive reste nécessaire.


### Point de contrôle CI — 2026-12-18 11:24 UTC

- Branche de travail : code runtime au commit `b8571cb3`; HEAD documentaire actuel `9a31548b`.
- Plume : commit épinglé `5be47a25`; run `50284538151` réussi pour la compilation et le WARP hors écran. Le test HWND est ignoré après échec de `GetBuffer(1)` (`0x887A0001`).
- DXBC SM5 : run `50284768492` réussi sur le commit `b8571cb3`, artefact `dxbc-sm5-diagnostics` publié.
- Build Windows complet : run `50284768465`, checkout récursif, assets privés, Ninja, MSVC, LLVM et préparation des ressources réussis ; étape `Configure Release` en cours au dernier contrôle. Build C++ et packaging pas encore commencés.
- Aucun ZIP exécutable final n'est disponible à ce stade.
- Progression globale maintenue à **66 %** jusqu'à la réussite du build complet et du packaging.


### Diagnostic du build Windows interrompu et optimisation du générateur — 2026-12-18

- Run Windows `50284768465` : CMake configure réussi en 210,9 s ; compilation commencée ; recompilation PowerPC terminée à 100 % ; génération du cache de shaders interrompue à 7,2202 % après la limite de 120 min.
- Les logs ne montrent aucune erreur fatale DXBC/C++ avant l'annulation. Le job a été automatiquement arrêté à sa limite de temps ; le packaging n'a donc pas commencé.
- Le générateur XenosRecomp a détecté environ **1 385 shaders uniques**. La progression était de 100/1 385 à l'arrêt, ce qui révèle que le cache complet est le goulot d'étranglement, et non CMake ou les sous-modules.
- Optimisations poussées dans XenosRecomp :
  - les expressions régulières invariantes de conversion HLSL sont maintenant compilées une seule fois au lieu d'être reconstruites pour chaque shader ;
  - le motif de déclaration des champs de descripteurs est lui aussi statique ;
  - `D3DPreprocess` n'est plus exécuté sur chaque shader réussi : `D3DCompile` effectue déjà le prétraitement ; le passage supplémentaire n'est conservé que pour diagnostiquer un échec et produire le dump demandé ;
  - le traitement parallèle utilise `std::execution::par` plutôt que `par_unseq`, car le callback effectue des appels COM, des allocations et des écritures de diagnostics synchronisées ;
  - le générateur affiche maintenant le nombre total de shaders, le débit shaders/seconde et le temps écoulé.
- Commits XenosRecomp : `e58dbd90` (optimisations DXBC) et `135dbcd0` (parallélisme et mesure de débit). Sous-module UnleashedRecomp mis à jour au commit `83e3a40f`.
- Le workflow Windows a été porté à sa limite maximale de 360 min et son heartbeat surveille désormais aussi `XenosRecomp.exe`, afin de mesurer le vrai processus compilateur.
- Une erreur d'édition a momentanément dupliqué une partie de la fin du YAML du workflow ; les deux runs immédiats correspondants ont échoué avant la création de jobs. Le fichier a été nettoyé et relu : 171 lignes, fin correcte sur l'upload artifact.
- Nouveau run intégration Windows : [50329183697](https://github.com/HakimDev-tech/UnleashedRecomp/actions/runs/50329183697), démarré sur le commit `e094ea1e`; checkout des sous-modules en cours au dernier contrôle.
- Validation DXBC après les changements XenosRecomp : [50328856931](https://github.com/HakimDev-tech/UnleashedRecomp/actions/runs/50328856931), réussite.
- **État global inchangé : 66 %.** Les optimisations de débit doivent être mesurées dans le build complet avant toute réévaluation.
