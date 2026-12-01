# Neuron Forge

> Jeu pédagogique en vue à la première personne sous **Unreal Engine 5.6** où l'on construit, entraîne et valide un réseau de neurones à l'intérieur d'un laboratoire.

Projet réalisé pour la matière **Réalité étendue et interactions multimodales** à l'**ENSIM** (Le Mans Université).

![Le grand hall de Neuron Forge : la Forge et l'hologramme géant](Docs/Images/NF_Hologramme.png)

---

## Sommaire

1. [Concept pédagogique](#concept-pédagogique)
2. [Gameplay](#gameplay)
3. [Notions du cours mises en œuvre](#notions-du-cours-mises-en-œuvre)
4. [Architecture technique](#architecture-technique)
5. [Installation, ouverture et compilation](#installation-ouverture-et-compilation)
6. [Scripts Python de l'éditeur](#scripts-python-de-léditeur)
7. [État d'avancement](#état-davancement)
8. [Roadmap](#roadmap)

---

## Concept pédagogique

Le deep learning est souvent enseigné de façon abstraite : des équations, des courbes de perte, du code. **Neuron Forge** rend ces notions *tangibles* en plaçant le joueur dans un laboratoire où le réseau de neurones devient un objet physique qu'il assemble de ses mains.

Le joueur **assemble de ses mains l'architecture d'un modèle**, comme un puzzle : il porte des pièces physiques jusqu'à la Forge (un module = une couche cachée, une orbe = un neurone, un cristal = une fonction d'activation, un levier = le taux d'apprentissage). Il **lance l'entraînement** et **observe** sur un hologramme géant la perte diminuer, les poids évoluer et les signaux circuler. La porte du laboratoire ne s'ouvre que si le modèle atteint la **précision cible** ; le joueur teste ensuite son modèle sur une vraie plante.

Ce que le joueur apprend en jouant :

- **Pourquoi la non-linéarité est indispensable** : sans couche cachée ou avec une activation linéaire, le réseau ne trace qu'une ligne droite et ne peut pas entourer la zone de survie de la plante, quel que soit le nombre d'epochs.
- **Ce qu'est une frontière de décision** : le carnet du labo montre en direct la zone où le modèle pense que la plante survit.
- **Qu'un modèle peut se tromper** : les erreurs sont entourées sur le carnet, et le pot de plante compare la prédiction à la réalité.
- **L'effet de la capacité du modèle** : trop peu de neurones, le modèle stagne ; assez de neurones, il converge.
- **L'influence des hyperparamètres** : un taux d'apprentissage trop faible ralentit l'entraînement, trop fort le rend instable.
- **Le rôle des fonctions d'activation** : ReLU, Sigmoid, Tanh et Linear n'ont pas le même comportement, ce que la couleur et l'intensité des neurones rendent visible.

### Le problème : la serre du labo

Le niveau jouable pose un problème concret. Le labo a fait **200 expériences** (dont 40 fiches abîmées à nettoyer) en variant deux réglages, la quantité d'**eau** et la quantité de **lumière** (de 0 à 10), et a noté pour chacune si elle a **survécu (1)** ou est **morte (0)**. Une plante ne survit que dans une **zone du milieu** (ni trop ni trop peu d'eau et de lumière) : la zone de survie est un îlot, que **aucune ligne droite ne peut entourer**. Comme le OU exclusif (XOR), le problème n'est donc pas linéairement séparable, mais il parle à tout le monde.

| Entrées | Sortie | Objectif |
|---|---|---|
| Eau (0 à 10), Lumière (0 à 10), normalisées entre -1 et 1 pour le réseau | Survie (probabilité entre 0 et 1) | 88 % de bonnes réponses sur le bac Validation (des plantes jamais vues) |

Le dataset **XOR** (4 exemples) reste dans le code : il sert aux tests automatisés du réseau et de la Forge.

![Le carnet du labo : la frontière de décision trouvée par le modèle](Docs/Images/NF_Carnet.png)

---

## Gameplay

Le joueur suit tout le cycle d'un projet de deep learning, en trois salles : **Salle des données**, puis **Forge**, puis **Serre**.

1. **Briefing de mission** : au lancement, un écran d'introduction en 4 pages (jeu en pause) présente le contexte, le problème de la serre (avec une mini-carte de la zone de survie), le cycle en 3 étapes (préparer les données, construire et entraîner, vérifier et utiliser) et les commandes. Il se rappelle à tout moment avec `H`. Pendant la partie, un panneau d'objectifs en haut à gauche coche les étapes (nettoyer, découper, assembler, entraîner, valider, tester, serre, fin) et compte les essais.
2. **Salle des données** : le joueur commence dans une salle où les **200 expériences** de la serre flottent en capsules dans un nuage de points 3D (eau d'un côté, lumière de l'autre, vert = la plante a survécu, rouge = elle est morte). Viser une capsule affiche sa **fiche** (numéro, eau, lumière, résultat). 40 fiches sont abîmées :
   - **valeurs impossibles** (hors de 0 à 10) : les capsules flottent hors des axes, au-dessus d'une bande rouge « hors échelle » ;
   - **valeurs manquantes** : capsules grises marquées « ? », alignées sur une rangée à part ; leur fiche dit « Eau : manquante (remplacée par 0) » ;
   - **doublons** : deux capsules superposées, la fiche signale « mêmes valeurs que l'expérience n° X » ;
   - **étiquettes fausses** : rien ne les distingue à l'œil, sauf leur couleur qui contredit leurs voisines. Le **scanner**, que l'on prend en main et que l'on pointe vers une zone, les fait clignoter.

   Le joueur a **deux mains** : le scanner se tient dans la main gauche (clic droit ou `F` pour le prendre ou le reposer), les capsules dans la main droite (`E` ou clic gauche). Il peut donc scanner une zone, attraper la capsule suspecte sans lâcher le scanner, et choisir ce qu'il jette. Le scanner jeté par erreur dans le recycleur n'est jamais recyclé : il retourne sur son socle. Le joueur attrape les capsules défectueuses et les jette dans le **recycleur**. Un tableau affiche les défauts restants (par type) et les **bonnes données jetées par erreur** ; au-delà de 3 erreurs, un conseil explique quoi jeter. Les défauts oubliés partent vraiment dans l'entraînement (une valeur manquante est lue comme 0, etc.) et le font échouer : voir « Calibrage du cycle des données ».
3. **Découpage** : la **machine de découpage** mélange les expériences gardées et les répartit, sur deux tapis roulants animés, entre le bac **Entraînement** (le modèle apprend dessus) et le bac **Validation** (des plantes jamais vues, pour le vérifier). Un levier choisit la proportion : 60/40, 70/30, 80/20, 90/10 (avec un avertissement : validation trop petite, sa note ne sera pas fiable) ou l'expérience **« Petit lot »** (20 expériences seulement). Quand il reste au plus 3 défauts et que le découpage est fait, la **porte de la Forge** s'ouvre.
4. **Assemblage du réseau sur la Forge** : dans le grand hall, l'atelier propose trois établis de pièces que le joueur attrape (`E`), porte et emboîte :
   - un **module de couche**, inséré dans l'une des 3 fentes de la Forge, ajoute une couche cachée ;
   - chaque **orbe-neurone** posée autour d'un module (jusqu'à 8) ajoute un neurone à cette couche ;
   - un **cristal d'activation** planté sur le module choisit sa fonction (ReLU orange, Tanh violet, Sigmoid vert, Linear bleu ; sans cristal, la couche est Linear) ;
   - le **levier** fait défiler le taux d'apprentissage (0,01 → 2).

   La Forge lit l'assemblage en continu et l'**hologramme géant** reconstruit le réseau en direct : chaque neurone est une sphère émissive, chaque poids un lien coloré selon son signe et épais selon son amplitude. Pendant l'entraînement, l'assemblage est verrouillé.
5. **Entraînement** : le joueur marche sur le **bouton au sol**. Le modèle n'apprend que sur le bac Entraînement, exemple par exemple, à 100 exemples par seconde : un bon modèle réussit en **10 à 30 secondes**, un modèle qui échoue s'arrête au bout de 32 secondes. Pendant ce temps :
   - les **courbes d'apprentissage** tracent en direct la réussite sur l'entraînement (bleu) et sur la validation (orange), avec l'objectif en vert, et une phrase de bilan ;
   - l'**écran d'état** donne les deux précisions, les plantes reconnues et un conseil en cas d'échec ;
   - le **carnet du labo** montre les plantes du bac Entraînement et colore la zone où le modèle pense que la plante survit, limite en jaune, erreurs entourées de blanc ;
   - **inspection d'un neurone** : en visant un neurone caché de l'hologramme, le joueur le sélectionne (il s'allume en blanc) et le carnet trace en cyan la ligne que ce neurone trace à lui seul. On voit ainsi que le modèle combine plusieurs lignes pour entourer l'îlot.
6. **Validation** : à **88 % sur la validation** (moyenne des 3 dernières epochs), un son de validation retentit et la porte de la serre s'ouvre. Sinon, le conseil aide : réseau trop simple, taux trop fort, données mal nettoyées, ou, avec le petit lot, modèle qui a « appris par cœur » ses 20 exemples (le jeu précise qu'ici un réseau plus gros n'y changerait presque rien).
7. **Phase de test** : près de la porte, un **pot de plante** s'active. Le joueur règle l'**arrosage** et la **lampe** (0 à 10) ; le modèle prédit la survie et la plante se redresse et verdit, ou se penche et brunit. La probabilité s'affiche, ainsi que la réponse de la vraie serre (« le modèle a raison » / « le modèle se trompe »).
8. **La serre** : la porte ouvre sur une vraie serre de 23 × 19 m, sous une verrière au crépuscule. **36 plantes** y sont rangées en grille 6 × 6 : l'arrosage augmente vers le fond (rampes de plus en plus fournies en gouttes, panneaux « Eau 0 » à « Eau 10 ») et la lumière augmente de gauche à droite (lampes de culture de plus en plus brillantes, panneaux « Lumière 0 » à « Lumière 10 »). Dès que le joueur entre, le modèle entraîné décide du sort de chaque plante : en vague depuis l'entrée, les plantes prédites vivantes poussent et fleurissent, les autres fanent et se courbent. Un tableau suspendu affiche le bilan : « Ton modèle a fait pousser X plantes sur 36. Il s'est trompé sur Z plantes. » Lumière chaude, lucioles et ambiance sonore en boucle (brise, gazouillis).
9. **Fin** : rejoindre le fond de la serre déclenche l'écran « Mission accomplie » : architecture, précision sur l'entraînement et sur la validation, essais, durée, **qualité des données** (défauts retirés, oubliés, bonnes données jetées), **découpage** choisi, leçon à retenir, boutons Rejouer / Quitter.

| Briefing : la serre | Briefing : la mission | Écran de fin |
|:---:|:---:|:---:|
| ![Briefing](Docs/Images/NF_IntroSerre.png) | ![Mission](Docs/Images/NF_IntroMission.png) | ![Fin](Docs/Images/NF_Fin.png) |

| Salle des données | Machine de découpage | Courbes d'apprentissage |
|:---:|:---:|:---:|
| ![Salle des données](Docs/Images/NF_SalleDonnees.png) | ![Découpage](Docs/Images/NF_Decoupage.png) | ![Courbes](Docs/Images/NF_Courbes.png) |

| Inspection d'un neurone : l'hologramme | Inspection d'un neurone : le carnet | Le nuage de données |
|:---:|:---:|:---:|
| ![Neurone visé](Docs/Images/NF_HoloNeurone.png) | ![Ligne du neurone](Docs/Images/NF_CarnetNeurone.png) | ![Nuage](Docs/Images/NF_NuageDonnees.png) |

**Deux mains** : scanner dans la main gauche, capsule dans la main droite.

![Deux mains](Docs/Images/NF_DeuxMains.png)

| Le carnet pendant l'entraînement | Test : plante en bonne santé | Test : plante qui fane |
|:---:|:---:|:---:|
| ![Carnet](Docs/Images/NF_CarnetEntrainement.png) | ![Pot sain](Docs/Images/NF_PotSain.png) | ![Pot fané](Docs/Images/NF_PotFane.png) |

| Pendant l'entraînement | Baies de serveurs et passerelles | Porte du labo |
|:---:|:---:|:---:|
| ![Entraînement](Docs/Images/NF_Entrainement.png) | ![Serveurs](Docs/Images/NF_Serveurs.png) | ![Porte](Docs/Images/NF_Porte.png) |

| Le grand hall | La Forge (module, orbes, cristal) | L'atelier |
|:---:|:---:|:---:|
| ![Hall](Docs/Images/NF_Entree.png) | ![Forge](Docs/Images/NF_Forge.png) | ![Atelier](Docs/Images/NF_Atelier.png) |

**Mains du chercheur** : peau couleur chair et manches de blouse blanche, sans aucun asset téléchargé. Le mesh du mannequin n'a que deux slots de material (`M_HeadLegs`, `M_Torso`), qui ne séparent pas mains et bras : le material `M_NF_ResearcherArms` découpe donc la peau et la manche à partir de la position de chaque point dans la pose de référence (nœud *Pre-Skinned Position*, insensible à l'animation), au niveau du plan du poignet, et masque tout ce qui n'est pas un bras. L'instance `MI_NF_ResearcherArms` règle les couleurs et les gants (`GloveAmount`, désactivés par défaut). Les assets du template ne sont pas modifiés.

![Mains du chercheur](Docs/Images/NF_Mains.png)

**La serre après l'animation** : le modèle 5 ReLU a fait pousser 6 plantes sur 36 et s'est trompé sur 2 (8 survivent dans la vraie serre).

![La serre](Docs/Images/NF_Serre.png)

**Contrôles (PC)** : `ZQSD`/`WASD` pour se déplacer, la souris pour regarder, `Espace` pour sauter, `E` ou clic gauche pour interagir avec l'objet visé. `H` ou `F1` pour revoir le briefing. À la manette : stick gauche/droit, `A` pour sauter, `X` pour interagir.

L'objet visé est mis en surbrillance et le réticule affiche l'action possible : « [E] Prendre : orbe-neurone », puis, la pièce en main, « [E] Insérer orbe-neurone dans le module » quand un emplacement compatible est à portée (réticule vert).

---

## Notions du cours mises en œuvre

| Notion | Utilisation dans Neuron Forge |
|---|---|
| **Trigger Box Collision** | Le bouton au sol détecte le joueur par overlap pour lancer l'entraînement ; l'entrée de la serre déclenche les prédictions ; une zone de fin de niveau détecte l'arrivée au fond de la serre. |
| **Porte animée** | La porte du labo s'ouvre via une timeline (courbe d'animation) en C++ lorsque la précision cible est atteinte. |
| **Bouton au sol** | Plaque de pression qui s'enfonce et s'illumine quand le joueur marche dessus, puis démarre l'entraînement. |
| **Text Render** | Affichage dans le monde 3D de la mission, du bilan de l'entraînement, des légendes du carnet du labo, des réglages et du verdict du pot de plante. |
| **Texture dynamique** | Le carnet du labo dessine en C++ une texture mise à jour en direct : la frontière de décision du modèle se colore pendant l'entraînement. |
| **Son de validation** | Son joué à la réussite du modèle, au moment de l'ouverture de la porte. |
| **Materials émissifs** | Les neurones brillent selon leur fonction d'activation (couleur) et leur valeur d'activation (intensité), grâce à des Material Instances dynamiques. |
| **Interactions multimodales** | Une interface d'interaction commune (`INFInteractable`) sépare l'objet interactif de la manière d'interagir (visée + touche sur PC, et plus tard main/contrôleur en VR). La prise en main des pièces (`UNFGrabberComponent`) accepte elle aussi une main VR comme source (`SetHoldSource`). |
| **Manipulation d'objets physiques** | Les pièces du puzzle sont des objets physiques que l'on attrape, porte, pose ou emboîte dans des emplacements (sockets) typés. |

---

## Architecture technique

### Principe

- **Toute la logique est en C++** : le réseau de neurones, l'entraînement, les interactions, le gameplay et l'interface.
- **Le contenu est généré par des scripts Python** exécutés dans l'éditeur (plugin *Python Editor Script*) : le niveau du labo, le placement des acteurs, les materials et les Blueprints enfants des classes C++.
- **Le personnage reprend celui du template First Person** : mesh, Anim Blueprint et assets Enhanced Input.

### Modules et classes C++ (module `ProjetNeuro`)

| Domaine | Classes | Rôle |
|---|---|---|
| Réseau de neurones | `FNFNeuralNetwork`, `FNFDenseLayer`, `FNFLayerConfig`, `ENFActivation` | Perceptron multicouche en C++ pur : propagation avant, rétropropagation, SGD avec mélange des exemples, initialisation Xavier/He, perte choisie automatiquement (entropie croisée binaire avec une sortie Sigmoid, MSE sinon). |
| Données | `FNFExperimentSet`, `FNFExperiment`, `ENFDataDefect` | Les 200 expériences brutes de la serre : 160 bonnes (graine 2026) et 40 corrompues (10 valeurs impossibles, 10 valeurs manquantes, 10 doublons, 10 étiquettes fausses), mélangées. Découpage entraînement / validation reproductible (60/40 à 90/10, ou « petit lot » de 20), scanner des étiquettes qui contredisent leurs voisines, conversion en dataset : ce qui n'a pas été nettoyé est lu tel quel (une valeur manquante devient 0). |
| Données | `FNFDataset` | Datasets d'entraînement : la serre (`MakeGreenhouse`, 160 expériences, valeurs brutes et normalisées, règle `GreenhouseSurvives`) et XOR (tests). |
| Entraînement | `ENFProblem`, `FNFTrainingProfile`, `FNFGreenhouseProfile` | Problème du niveau et réglages calibrés (précision et perte cibles, epochs max, vitesse, taux de départ). |
| Entraînement | `UNFTrainerComponent` | Entraînement réparti sur les frames (epochs par seconde réglables) ; états Idle / Training / Succeeded / Failed ; cible : précision 100 % **et** perte < 0,1 ; échec après 2000 epochs ; événements `OnStateChanged` et `OnProgress`. |
| Interaction | `INFInteractable` | Interface commune à tous les objets interactifs : `CanInteract`, `Interact`, `OnFocusBegin`, `OnFocusEnd`, `GetInteractionPrompt`. L'objet ne sait pas comment on interagit avec lui. |
| Interaction | `UNFInteractorComponent` | Ce qui interagit : un rayon depuis la caméra (PC) ou depuis un composant quelconque via `SetTraceSource` (contrôleur VR), et `InteractWith` pour un contact direct (main VR). |
| Interaction | `UNFGrabberComponent` | Prise en main : la pièce attrapée flotte devant la caméra (ou dans une main VR via `SetHoldSource`) ; posée près d'un emplacement compatible, elle s'y emboîte. |
| Forge | `ANFPiece`, `UNFSocketComponent` | Pièce physique du puzzle (orbe, cristal) et emplacement typé qui l'accueille ; emboîtement par proximité, retour automatique si une pièce tombe hors du hall, verrouillage pendant l'entraînement. |
| Forge | `ANFLayerModule` | Module de couche : 8 emplacements d'orbes en couronne + 1 emplacement de cristal ; résumé flottant « 4 neurones · Tanh ». |
| Forge | `ANFForge` | Rail d'assemblage (entrées, 3 fentes, sortie) : lit les modules insérés et envoie l'architecture à l'hologramme. |
| Forge | `ANFLever` | Levier du taux d'apprentissage : chaque traction passe au cran suivant, cadran lumineux. |
| Interaction | `ANFInteractableActor` | Acteur interactif de base : mesh, texte d'aide, surbrillance (paramètre de material `Highlight` + Custom Depth), événement `OnInteracted`. |
| Joueur | `ANFCharacter` | Personnage FPS en C++ reprenant la configuration du template (bras FP, corps en ombre, caméra sur la tête, FOV first person) et ses assets ; ajoute l'action « Interagir ». |
| Joueur | `UNFResearcherArmsComponent` | Bras de chercheur à la première personne : mesh posable placé par cinématique inverse à deux os (épaule, coude, poignet), mains devant la caméra au repos (balancement de marche) et de part et d'autre de la pièce tenue. Les bras du template, qui pendent hors du champ, restent cachés pour porter la caméra. |
| Joueur | `ANFPlayerController`, `ANFPlayerCameraManager`, `ANFHUD` | Contrôleur, limites de caméra du template, réticule, texte d'aide et messages temporaires dessinés au Canvas. |
| Règles | `ANFGameMode` | Associe le personnage, le contrôleur et le HUD du jeu. |
| Interface | `SNFIntroWidget` | Briefing de mission animé en 4 pages (Slate) : flou d'arrière-plan, fondus, navigation clavier / souris / manette. |
| Interface | `SNFObjectivesWidget` | Panneau d'objectifs en jeu : étapes cochées au fil de la partie, étape courante en surbrillance, nombre d'essais. |
| Interface | `SNFEndScreenWidget` | Écran « Mission accomplie » : statistiques, leçon pédagogique, Rejouer / Quitter. |
| Interface | `NFUIStyle` | Charte graphique commune : couleurs, polices, cartes arrondies, styles de boutons. |
| Labo | `ANFNetworkBuilder` | Holotable : configuration du réseau (actions `ENFConfigAction`), conseils pédagogiques, visualisation 3D en instances (neurones = sphères colorées selon l'activation et lumineuses selon leur valeur, poids = cylindres bleus/rouges selon le signe et épais selon l'amplitude), défilement des exemples XOR. |
| Labo | `ANFConfigButton` | Bouton mural de configuration (première version du jeu, remplacée par la Forge ; conservé pour les tests et d'autres niveaux). |
| Labo | `ANFFloorButton` | Bouton au sol : trigger Box Collision qui détecte le joueur, plaque qui s'enfonce et s'illumine, lance l'entraînement. |
| Labo | `ANFStatusDisplay` | Écran d'état en Text Render : mission, architecture, epoch, perte, précision, prédictions sur les 4 cas, conseil. |
| Labo | `ANFLabDoor` | Porte coulissante animée par une timeline (`FTimeline` + courbe ease-in-out) ; s'ouvre à la réussite avec le son de validation ; voyant rouge → vert. |
| Labo | `ANFExitTrigger` | Zone de fin de niveau (Box Collision) derrière la porte. |
| Données | `ANFDataRoom`, `ANFDataCapsule` | Salle des données : les 200 expériences en capsules dans un nuage de points 3D (eau sur X, lumière sur Y, vert = survie, rouge = mort, gris « ? » = valeur manquante, hors échelle au-delà des axes, doublons superposés). Fiche au HUD quand on vise une capsule, compteurs « défauts restants » et « bonnes données jetées par erreur », conseil si le joueur jette trop de bonnes données. |
| Données | `ANFSplitMachine`, `ANFSplitLever` | Machine de découpage : mélange les expériences gardées et les répartit sur deux tapis roulants animés entre le bac Entraînement et le bac Validation ; levier de proportion (60/40, 70/30, 80/20, 90/10, petit lot de 20) ; avertissement si la validation compte moins de 25 expériences ; demande de relancer si les données ou le réglage changent ; ouvre la porte de la Forge quand les données sont propres (3 défauts au plus) et découpées. |
| Données | `ANFDataRecycler`, `ANFDataScanner` | Recycleur où l'on jette les capsules défectueuses ; scanner tenu en main qui fait clignoter, dans la zone visée, les capsules dont le résultat contredit leurs voisines. |
| Forge | `ANFLearningCurves` | Courbes d'apprentissage en direct (texture dynamique) : réussite sur le bac Entraînement (bleu) et sur le bac Validation (orange), objectif de validation en pointillés verts, et une phrase de bilan : réussi, « appris par cœur » (petit lot) ou modèle qui n'apprend même pas ses exemples (réseau trop simple ou données mal nettoyées). |
| Serre | `ANFLabNotebook` | Carnet du labo : graphique eau / lumière des expériences et frontière de décision en direct, dessinés dans une texture dynamique. Inspection d'un neurone : quand le joueur vise un neurone caché de l'hologramme (il s'allume en blanc), le carnet trace en cyan la frontière de ce neurone à lui seul, calculée avec le vrai réseau, et hachure le côté où il s'allume. Pour la première couche c'est une ligne droite ; pour une couche plus profonde, le carnet explique qu'elle n'est plus droite. |
| Serre | `ANFPlantPot`, `ANFPlantControl` | Phase de test : pot de plante dont l'aspect suit la prédiction du modèle, commandes Arrosage et Lampe, comparaison avec la vraie serre. |
| Serre | `ANFGreenhouse` | La serre derrière la porte : à l'entrée (Box Collision), le modèle validé prédit le sort de chaque plante de la grille, l'animation part en vague depuis l'entrée et un panneau affiche le bilan « Ton modèle a fait pousser X plantes sur Y, il s'est trompé sur Z ». Lance l'ambiance sonore de la serre. |
| Serre | `ANFGreenhousePlant` | Plante en formes de base (pot, tige, feuilles, fleur) : jeune pousse en attente, puis pousse et fleurit en direct (survie prédite) ou fane, brunit et se courbe (mort prédite). |
| Serre | `ANFSprinklerRow`, `ANFFireflies` | Rampe d'arrosage dont les gouttes sont d'autant plus nombreuses que la rangée est arrosée ; lucioles qui volettent et scintillent. |
| Ambiance | `ANFLabAmbience` | Ambiance réactive : couleur et intensité envoyées à la Material Parameter Collection `MPC_NF_Lab` et aux lumières taguées `NFMood` (cyan au repos, orange pulsé pendant l'entraînement, flash vert à la réussite, alerte rouge à l'échec). |
| Ambiance | `ANFAnimatedProp` | Décor animé : rotation, flottement, couronne d'objets en orbite, accélère pendant l'entraînement (hologrammes, cubes de données). |

**Décor du labo** : ambiance sombre de laboratoire de nuit, sol miroir quadrillé de lignes lumineuses, liserés néon sur les murs, les piliers, la porte et les panneaux, baies de serveurs couvertes de LED qui clignotent, socle et anneau holographiques animés au-dessus de l'holotable, cubes de données en orbite, brume volumétrique. Des impulsions lumineuses parcourent les poids du réseau, plus vite pendant l'entraînement. Toute la salle change de couleur selon l'état du modèle.

**Parcours pédagogique prévu** : la Forge vide (aucune couche cachée) plafonne à 70 % (« le modèle ne trace qu'une ligne droite : impossible d'entourer la zone où la plante survit ») ; un module garni d'orbes mais sans cristal est Linear et échoue aussi ; avec 1 à 3 orbes, la couche manque de capacité ; avec 4 à 6 orbes et un cristal ReLU (taux 0,1), le modèle dépasse 88 % sur la validation en 10 à 30 secondes, la porte s'ouvre et le pot de plante s'active. Un réseau plus gros (6-6-6) réussit aussi : sur ce problème, la taille compte peu ; ce sont les données (nettoyage, nombre d'exemples) qui font la différence.

### Arborescence

```
ProjetNeuro/
├── ProjetNeuro.uproject     Projet UE 5.6 (module C++ + plugins Python)
├── Source/
│   ├── ProjetNeuro.Target.cs
│   ├── ProjetNeuroEditor.Target.cs
│   └── ProjetNeuro/         Code C++ du jeu
│       ├── Core/            GameMode
│       ├── Interaction/     Interface commune, interacteur, acteur interactif de base
│       ├── NeuralNetwork/   Réseau de neurones, activations, datasets
│       ├── Lab/             Holotable, boutons, bouton au sol, écran, porte, sortie
│       ├── Player/          Personnage, contrôleur, caméra, HUD
│       ├── Training/        Composant d'entraînement
│       ├── UI/              Briefing, objectifs, écran de fin (Slate)
│       └── Tests/           Tests d'automatisation
├── Content/
│   ├── Python/              Scripts Python de génération du contenu
│   ├── FirstPerson/         Personnage et assets du template
│   └── NeuronForge/         Contenu généré par les scripts
│       ├── Audio/           Effets sonores (S_NF_*)
│       ├── Blueprints/      Blueprints enfants des classes C++ (BP_NF_*)
│       ├── Maps/            Niveau du labo L_Lab
│       └── Materials/       Materials et instances (M_NF_*, MI_NF_*)
├── Docs/Images/             Captures d'écran du README
├── RawAssets/Audio/         Sons WAV générés (source de l'import)
└── Config/                  Configuration du projet (carte et GameMode par défaut : L_Lab, BP_NF_GameMode)
```

---

## Installation, ouverture et compilation

### Prérequis

- **Unreal Engine 5.6** (testé avec 5.6.1)
- **Visual Studio 2022** avec les charges de travail *Développement Desktop en C++* et *Développement de jeux en C++*
- **Git** et **Git LFS** (les fichiers `.uasset` et `.umap` sont stockés avec LFS)

### Récupérer le projet

```bash
git lfs install
git clone https://github.com/adam-hassen/neuron-forge.git
```

Si le dépôt a été cloné sans LFS, récupérez les assets avec `git lfs pull`.

### Compiler

**Option 1 : depuis l'Explorateur Windows**
1. Clic droit sur `ProjetNeuro.uproject` → *Generate Visual Studio project files*.
2. Ouvrez `ProjetNeuro.sln`, choisissez la configuration **Development Editor** / **Win64** et compilez.

**Option 2 : en ligne de commande** (l'éditeur doit être fermé)

```bat
"<UE_5.6>\Engine\Build\BatchFiles\Build.bat" ProjetNeuroEditor Win64 Development -Project="<chemin>\ProjetNeuro.uproject" -WaitMutex
```

`<UE_5.6>` désigne le dossier d'installation du moteur, par exemple `C:\Program Files\Epic Games\UE_5.6`.

> **Projet sur un lecteur réseau ?** Sur certains partages réseau, la date de modification des fichiers n'est pas mise à jour de façon fiable : Unreal Build Tool peut alors annoncer `Result: Succeeded` sans rien recompiler. Si une modification ne semble pas prise en compte, vérifiez que la sortie contient des lignes `[n/m] Compile`, ou mettez à jour la date des fichiers modifiés (`touch` sous Git Bash) avant de recompiler.

### Ouvrir et jouer

Double-cliquez sur `ProjetNeuro.uproject`. Si l'éditeur propose de recompiler des modules manquants, acceptez. L'éditeur s'ouvre sur le niveau du labo `L_Lab` (`Content/NeuronForge/Maps`) : lancez-le avec **Play**.

---

## Scripts Python de l'éditeur

Les scripts se trouvent dans `Content/Python/` et sont exécutés en mode *headless* (sans interface, **éditeur fermé**) :

```bat
"<UE_5.6>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<chemin>\ProjetNeuro.uproject" -run=pythonscript -script="<chemin absolu du script .py>" -unattended -nullrhi
```

**Pour régénérer tout le contenu du jeu** (sons, materials, Blueprints, niveau) :

```bat
"<UE_5.6>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<chemin>\ProjetNeuro.uproject" -run=pythonscript -script="<chemin>\Content\Python\nf_build_all.py" -unattended -nullrhi
```

Le rapport est écrit dans `Saved/nf_build_report.txt`. `nf_validate_content.py` vérifie ensuite, dans un nouveau processus, que tout a bien été enregistré (`Saved/nf_validate_report.txt`).

| Script | Rôle |
|---|---|
| `nf_build_all.py` | Point d'entrée : sons → materials → Blueprints → niveau `L_Lab`, avec rapport. |
| `nf_audio.py` | Synthèse des 7 effets sonores en Python pur (WAV dans `RawAssets/Audio/`) : validation (arpège do-mi-sol-do), clic, bouton au sol, lancement, échec, porte, fin de niveau. |
| `nf_assets.py` | Materials (`M_NF_Instanced` lu par instance, `M_NF_Highlight` avec paramètre `Highlight`, `M_NF_Surface`) et leurs instances ; décor animé (`MPC_NF_Lab`, `M_NF_Trim` liserés d'ambiance, `M_NF_FloorGrid` grille lumineuse, `M_NF_ServerLEDs` LED aléatoires, `M_NF_Holo` anneaux holographiques) ; import des sons ; Blueprints enfants `BP_NF_*` avec materials et sons assignés. |
| `nf_level.py` | Construction du niveau `L_Lab`, un grand hall de 45 × 30 m sur 10 m de haut : atelier (3 établis garnis de 4 modules, 20 orbes et 8 cristaux), Forge et levier, hologramme géant, bouton au sol, écran d'état, panneau « mode d'emploi », porte ; la serre (verrière, 36 plantes en grille 6 × 6, rampes d'arrosage, lampes de culture, panneaux, tableau du bilan, lucioles) et la zone de sortie au fond ; passerelles, piliers, liserés, baies de serveurs, hologrammes animés ; éclairage d'ambiance, projecteurs, brume volumétrique et acteur d'ambiance. |
| `nf_validate_content.py` | Contrôle du contenu enregistré : materials et sons des Blueprints, acteurs du niveau (Forge, levier, 4 modules, 20 orbes, 8 cristaux) et leurs références, GameMode. |
| `nf_check_env.py` | Vérifie que Python fonctionne, que les classes C++ du jeu sont chargées et que le personnage a bien récupéré les assets du template (rapport dans `Saved/nf_check_env.txt`). |
| `nf_dump_template.py` | Inventaire des Blueprints du template First Person : composants, assets, réglages et mappings d'entrée (rapport dans `Saved/nf_dump_template.txt`). |

Ils peuvent aussi être lancés depuis l'éditeur ouvert : *Outils → Exécuter un script Python*.

---

## Tests automatisés

Le réseau de neurones est couvert par des tests d'automatisation Unreal (`Source/ProjetNeuro/Tests/`), visibles dans *Outils → Session Frontend → Automation* sous `NeuronForge`. En ligne de commande (éditeur fermé) :

```bat
"<UE_5.6>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<chemin>\ProjetNeuro.uproject" -ExecCmds="Automation RunTests NeuronForge; Quit" -unattended -nullrhi -TestExit="Automation Test Queue Empty"
```

| Test | Ce qu'il vérifie |
|---|---|
| `Activations` | Valeurs des fonctions d'activation, stabilité numérique de Sigmoid, cycle des activations. |
| `Determinism` | Même graine ⇒ mêmes poids ; nombre de paramètres ; perte choisie automatiquement. |
| `GradientCheck` | Les gradients de la rétropropagation correspondent aux dérivées numériques (écart < 0,0002). |
| `XORSolved` | `2 - 4 Tanh - 1 Sigmoid` résout XOR (100 %). |
| `XORLinearFails` | Sans couche cachée, ou avec une couche cachée Linear, XOR reste à 50 % : **la non-linéarité est indispensable**. |
| `Greenhouse.Dataset` | Serre : 160 expériences reproductibles, entrées brutes 0-10 et normalisées -1/1, 25 à 50 % de survies, un peu de bruit (moins de 10 %), règle de la zone de survie. |
| `Greenhouse.LabSuccessOpensDoor` | Holotable en mode serre : dataset et réglages chargés, 5 ReLU réussit en moins de 30 s de jeu, la porte s'ouvre, prédictions ponctuelles cohérentes. |
| `Greenhouse.LinearModelFails` | Sans couche cachée : échec sous 80 % et conseil « ligne droite ». |
| `Greenhouse.Notebook` | Carnet du labo : fond neutre avant l'entraînement, zone verte au centre et rouge dans les coins après la réussite, erreurs entourées = expériences mal prédites. |
| `Greenhouse.PlantPot` | Pot de plante : verrouillé avant la validation, commande d'arrosage (cran par cran, de 10 à 0), prédictions cohérentes avec la vraie serre sur au moins 90 % des 121 réglages (117 mesurés). |
| `Data.Experiments` | 200 expériences, 40 défauts (10 de chaque type), valeurs impossibles hors de 0..10, valeurs manquantes lues comme 0, doublons identiques, étiquettes fausses contraires à la vraie serre ; le scanner repère au moins 8 étiquettes fausses sur 10. |
| `Data.Split` | Découpage 60/40 à 90/10 : proportions exactes, aucune expérience perdue ni en double, reproductible ; petit lot de 20. |
| `Data.DataRoom` | Salle des données : 200 capsules bien placées, fiche (manquante, impossible, doublon, scanner), recycleur, retour à sa place d'une capsule relâchée ailleurs, comptage des défauts et des bonnes données jetées, règle des doublons, seuil de 3 défauts. |
| `Data.SplitMachine` | Machine de découpage : refus tant que les données sont sales, découpage animé jusqu'au bout, 70 % en entraînement sans rien perdre, la Forge reçoit les deux bacs, la porte s'ouvre ; levier 80/20, 90/10 (validation trop petite), petit lot (20 / reste), retour à 60/40 ; données modifiées après coup = découpage à relancer. |
| `Data.LearningCurves` | 5 ReLU sur données propres : réussite décidée par la validation, une valeur par epoch pour chaque courbe, courbes et objectif tracés aux bons endroits. Petit lot : 100 % en entraînement, 83 % en validation, échec, bilan et conseil « appris par cœur / il manque des exemples ». |
| `Data.Calibration` | Mesures sur 8 découpages (voir « Calibrage du cycle des données »). |
| `Greenhouse.NeuronInspection` | Viser un neurone caché le sélectionne (pas une entrée, pas à côté) ; pour un neurone de la couche 1, la frontière cyan suit exactement la droite w₁·eau + w₂·lumière + b = 0 (6 points sur 6) ; couche 2 : le carnet dit que ce n'est plus une ligne droite ; neurone d'une couche disparue : inspection effacée. |
| `Greenhouse.GreenhouseRoom` | Serre 6 × 6 : refusée tant que le modèle n'est pas validé ; après l'entraînement, chaque plante reçoit son verdict, le bilan (plantes poussées, erreurs, survies réelles) correspond aux prédictions, au plus 4 erreurs sur 36, toutes les animations se terminent. |
| `Greenhouse.Calibration` | Mesures ci-dessous ; vérifie que le linéaire plafonne sous 80 % et que 4 à 6 neurones Tanh ou ReLU (taux 0,1) atteignent 95 % en moins de 40 epochs. |
| `Smoke.ResearcherHands` | En jeu : les deux mains sont devant la caméra et dans le champ, au repos et pièce en main ; elles encadrent la pièce tenue. |
| `Interaction.Interactor` | Dans un monde de test : rayon, distance maximale, focus et surbrillance, interaction, objet désactivé, source de visée de type contrôleur VR, interaction directe sans rayon. |
| `Lab.BuilderEditing` | Actions de configuration et leurs limites, verrouillage pendant l'entraînement, bouton lié à une couche absente puis présente. |
| `Lab.FloorButtonStartsTraining` | Un pawn qui entre dans la Box Collision du bouton au sol lance l'entraînement ; le bouton se relâche quand il repart. |
| `Lab.XORSuccessOpensDoor` | Bout en bout : `2 - 4 Tanh - 1 Sigmoid` réussit (57 epochs) et la porte s'ouvre complètement. |
| `Lab.ForgeAssembly` | Puzzle de la Forge : module vide ignoré, orbes = neurones, cristal = activation, emboîtement par proximité, types incompatibles refusés, prise en main d'une pièce emboîtée, verrouillage pendant l'entraînement. |
| `Lab.LinearModelKeepsDoorClosed` | Sans couche cachée : échec, porte fermée, conseil « Ajoutez une couche », configuration de nouveau modifiable. |

**Test de fumée du niveau réel** (`Smoke.LabPlaythrough`, contexte jeu uniquement) : il lance le jeu sur `L_Lab` et rejoue le parcours du joueur : briefing ; dans la salle des données, une capsule « valeur impossible » visée, prise et jetée au recycleur, le scanner pris en main qui fait clignoter une étiquette fausse, le reste du nettoyage, un tour complet du levier de découpage, la machine lancée en la visant, découpage animé et ouverture de la porte de la Forge ; puis module attrapé en le visant puis inséré dans la fente 1, 4 orbes et un cristal Tanh emboîtés, tour complet du levier, bouton au sol, validation du modèle, ouverture de la porte, réglage de l'arrosage du pot, entrée dans la serre (36 plantes, bilan affiché, au plus 4 erreurs, animation terminée), arrivée au fond de la serre et écran de fin. L'écran de fin est vérifié (40 défauts retirés, découpage 70 / 30, validation ≥ 88 %). Résultat actuel : découpage 112 / 48, porte de la serre ouverte en 22 s (10 epochs), 5 plantes poussées sur 36, 3 erreurs.

```bat
"<UE_5.6>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "<chemin>\ProjetNeuro.uproject" -game -nullrhi -nosound -ExecCmds="Automation RunTests NeuronForge.Smoke; Quit" -TestExit="Automation Test Queue Empty"
```

**Captures de contrôle visuel** (`Smoke.Screenshots`) : il capture les 4 pages du briefing, 6 vues du labo au repos (entrée, holotable, console, mode d'emploi, porte, serveurs), une vue pendant l'entraînement, le carnet, le pot sain et fané, 5 vues de la serre (vague, tableau du bilan, vue d'ensemble après l'animation, allée, fond) et l'écran de fin dans `Saved/Screenshots/NF_*.png`. Il demande un vrai rendu : remplacer `-nullrhi` par `-RenderOffscreen -ResX=1280 -ResY=720` dans la commande ci-dessus.

### Calibrage de la serre

Le niveau jouable utilise le problème de la serre : **160 expériences** (graine 2026), eau et lumière entre 0 et 10, la plante survit dans une zone ovale au milieu (centre eau 5 / lumière 5,5, rayons 3,3 et 3,1). Un bruit de mesure (écart-type 0,35) rend **7 expériences trompeuses** près de la frontière ; **30 %** des plantes survivent. Les entrées sont normalisées entre -1 et 1 pour le réseau.

Mesures du test `Greenhouse.Calibration` (même procédure d'entraînement que le jeu : SGD exemple par exemple, poids graine 42) :

| Architecture | Taux | 95 % atteint en | Meilleure précision |
|---|:---:|:---:|:---:|
| sans couche cachée | 0,5 | jamais | 70 % (répond toujours « meurt ») |
| 8 Linear / 8 Linear + 8 Linear | 0,1 | jamais | 70 % |
| 2 ou 3 Tanh | 0,5 | jamais | 82-83 % |
| 3 Tanh | 0,1 | 50 epochs (au-delà du maximum) | 96 % |
| **4 ReLU** | 0,1 | **10 epochs** | 98 % |
| **5 ReLU** | 0,1 | **16 epochs** | 99 % |
| **6 ReLU** | 0,1 | **11 epochs** | 99 % |
| **4 Tanh** | 0,1 | **33 epochs** | 96 % |
| **5 Tanh** | 0,1 | **23 epochs** | 98 % |
| **6 Tanh** | 0,1 | **23 epochs** | 98 % |
| 4 Tanh + 4 Tanh | 0,1 | 30 epochs | 99 % |
| 6 Sigmoid | 1,0 | 108 epochs | 95 % |
| 5 Tanh | 0,5 | jamais | 83 % (taux trop fort) |
| 5 Tanh | 2,0 | jamais | 89 % (instable) |
| 5 Tanh | 0,01 | 176 epochs | 98 % (taux trop faible) |

**Réglages historiques** (avant le cycle des données, quand le modèle était jugé sur ses propres exemples ; voir « Calibrage du cycle des données » pour les réglages actuels) : précision cible **95 %** (le modèle linéaire plafonne à 70 %, le bruit empêche d'atteindre 100 %), perte cible 0,3, **40 epochs au maximum**, **1,2 epoch par seconde**, taux d'apprentissage de départ **0,1**. Un bon modèle réussit donc en **8 à 28 secondes** de jeu ; un modèle qui échoue s'arrête au bout de 33 secondes. L'entraînement avance exemple par exemple, si bien que l'hologramme et la frontière de décision évoluent en continu.

### Calibrage du cycle des données

L'entraînement de la serre utilise désormais deux jeux : le modèle apprend sur le bac **Entraînement** et la réussite se juge sur le bac **Validation** (des expériences qu'il n'a jamais vues), avec une précision de validation moyennée sur 3 epochs. Le rythme est fixé en exemples : **100 exemples par seconde, 3200 au plus (32 s)**, si bien qu'un petit jeu d'entraînement fait plus d'epochs dans le même temps de jeu.

Mesures du test `Data.Calibration` (vrai composant d'entraînement, 5 ReLU, taux 0,1, découpage 70/30, **8 découpages différents** pour ne pas conclure sur un coup de chance) :

| Données d'entraînement | Réussites (validation ≥ 88 %) | Précision de validation |
|---|:---:|---|
| Propres, 5 ReLU | **8/8**, en 9 à 25 s | 90-96 % |
| Propres, gros réseau 6-6-6 ReLU | **8/8** | 90-96 % |
| Propres, 5 Tanh | 3/8 (Tanh apprend plus lentement au taux 0,1) | 77-94 % |
| 3 défauts restants (1 impossible, 1 manquant, 1 étiquette fausse) | 7/8 | 86-96 % |
| 1 défaut de chaque type (4 restants) | 3/8 | 76-92 % |
| Tous les défauts (40) | **0/8** | 68-82 % au mieux (72 % en moyenne) |
| Petit lot de 20 expériences, 5 ReLU | 1/8 | entraînement 95-100 %, validation 76-90 % |

Avec un seul découpage (graine 7), chaque type de défaut laissé seul fait chuter la validation : valeurs impossibles 63 %, étiquettes fausses 74 %, valeurs manquantes 86 % ; les doublons ont peu d'effet (90 %).

**Choix qui en découlent** : précision de validation cible **88 %** (la validation ne compte qu'une cinquantaine d'expériences, sa note varie de quelques points d'un découpage à l'autre) ; la porte vers la Forge s'ouvre quand il reste **au plus 3 défauts**.

**Surapprentissage, constat honnête** : sur ce problème à deux entrées, un réseau trop gros ne surapprend pas de façon visible. Le 6-6-6 (le plus gros possible avec 20 orbes) réussit aussi bien que le 5 ReLU. Une simulation hors jeu sur 5 graines donne le même résultat pour un 3 × 16, même après 300 à 800 epochs. Ce qui provoque vraiment un surapprentissage reproductible, c'est le **manque de données** : avec un petit lot de 20 expériences, le modèle apprend ses exemples par cœur (95 à 100 %) mais ne fait que 76 à 90 % sur la validation. Le jeu le montre avec l'expérience « Petit lot » et dit clairement que, sur ce problème, la taille du réseau compte peu.

**Mesures de calibrage XOR** (graine 42, arrêt à 100 % de précision et perte < 0,1) :

| Architecture | Taux d'apprentissage | Résultat |
|---|:---:|---|
| 2 - 1 Sigmoid (sans couche cachée) | 0,5 | ❌ bloqué à 50 % |
| 2 - 8 Linear - 1 Sigmoid | 0,5 | ❌ bloqué à 50 % |
| 2 - 2 Tanh - 1 Sigmoid | 0,5 | ❌ bloqué à 50 % (trop peu de neurones avec cette initialisation) |
| 2 - 4 Tanh - 1 Sigmoid | 0,5 | ✅ 55 epochs |
| 2 - 4 Tanh - 4 Tanh - 1 Sigmoid | 0,3 | ✅ 55 epochs |
| 2 - 8 ReLU - 1 Sigmoid | 0,1 | ✅ 132 epochs |
| 2 - 4 Sigmoid - 1 Sigmoid | 1,0 | ✅ 171 epochs |
| 2 - 4 Tanh - 1 Sigmoid | 0,01 | ✅ 2067 epochs (taux trop faible : très lent) |

---

## État d'avancement

| Étape | Contenu | État |
|---|---|---|
| 0 | Dépôt Git + LFS, conversion du template en projet C++, activation de Python | ✅ Terminé |
| 1 | Réseau de neurones en C++ et test automatisé sur XOR | ✅ Terminé |
| 2 | Interface d'interaction commune, personnage C++, HUD | ✅ Terminé |
| 3 | Acteurs du labo : holotable, boutons, bouton au sol, écran d'état, porte, son | ✅ Terminé |
| 4 | Génération du contenu en Python : materials, son, Blueprints, niveau `L_Lab` | ✅ Terminé |
| 5 | Test de bout en bout et finitions | ✅ Terminé |
| 6 | Interface « pro » : briefing animé, objectifs en jeu, écran de fin | ✅ Terminé |
| 7 | Refonte visuelle du labo : ambiance sci-fi, éclairage réactif, animations | ✅ Terminé |
| 8 | Forge à pièces (puzzle physique) et grand hall de 45 × 30 m | ✅ Terminé |
| 9 | La serre : dataset, calibrage, holotable / Forge / écran d'état en mode serre | ✅ Terminé |
| 10 | Carnet du labo (frontière de décision en direct) | ✅ Terminé |
| 11 | Phase de test : le pot de plante | ✅ Terminé |
| 12 | Textes, tests et README pour la serre | ✅ Terminé |
| 13 | Mains de chercheur (peau, manches de blouse, gants en option) | ✅ Terminé |
| 14 | La vraie serre derrière la porte : 36 plantes animées, bilan du modèle, ambiance | ✅ Terminé |
| 15 | Cycle des données : expériences brutes, défauts, découpage, validation, calibrage honnête | ✅ Terminé |
| 16 | Salle des données : nuage de capsules, fiche, recycleur, scanner | ✅ Terminé |
| 17 | Machine de découpage, levier de proportion, petit lot, porte de la Forge | ✅ Terminé |
| 18 | Courbes d'apprentissage entraînement / validation, réussite sur la validation | ✅ Terminé |
| 19 | Inspection d'un neurone dans le carnet du labo | ✅ Terminé |
| 20 | Textes, briefing, objectifs, écran de fin et parcours de fumée du cycle complet | ✅ Terminé |

---

## Roadmap

**Réalisé**
- Niveau XOR jouable de bout en bout (MVP), puis Forge à pièces dans un grand hall.
- Problème concret de la serre, carnet du labo avec frontière de décision en direct, phase de test sur un pot de plante.
- Mains de chercheur à la première personne et vraie serre où le modèle fait pousser 36 plantes.
- Cycle complet d'un projet : salle des données (nettoyage, découpage), Forge (courbes entraînement / validation, inspection d'un neurone), serre.

**Après le MVP**
- **Nouveaux niveaux et datasets** : spirales, plusieurs espèces de plantes (classification multi-classes), données réelles, chacun avec sa propre précision cible ; un jeu de test final, distinct de la validation ; l'arrêt anticipé (early stopping) expliqué avec les courbes.
- **Optimiseurs supplémentaires** (Momentum, Adam) et choix de la fonction de perte.
- **Mode réalité virtuelle** : interactions à la main ou au contrôleur grâce à l'interface `INFInteractable` et au `UNFGrabberComponent` déjà prévus pour une main VR.
- **Interface UMG** pour le menu principal et les explications pédagogiques.
- **Retour pédagogique** : messages d'aide quand le modèle échoue (par exemple « Essayez d'ajouter une couche cachée »).
