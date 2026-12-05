+++
title = "Fichiers et visionneuses de médias"
summary = "Importer des fichiers dans une base, les types acceptés, les visionneuses PDF, image, audio, vidéo et 3D, ce qu'elles n'exécutent jamais, et ce que fait un mot de passe de contrainte aux fichiers."
keywords = "fichiers médias blobs envoi import pdf image audio vidéo 3d gltf obj stl visionneuse svg html scripts 4 Gio range chiffré padme contrainte leurre effacement supprimer espace utilisé"
+++

La médiathèque importe des fichiers dans la base, avec le bouton ou par glisser-déposer. Chaque fichier montre une barre de progression et ses erreurs nommées (type, taille, occupé, plus de place, lecture seule). La médiathèque indique l'espace utilisé par la base, et une suppression retire l'enregistrement et son fichier.

## Ce qui est accepté {#types}

| Famille | Types |
|---|---|
| Images | png, jpeg, webp, avif, gif |
| Vidéo | mp4, webm, ogg, mov |
| Audio | mp3, flac, wav, m4a, opus |
| Documents | pdf |
| 3D | glTF (json, glb), OBJ, STL |

Un fichier est lu morceau par morceau, jamais entier en mémoire, et pèse 4 Gio au plus. xnote compare les premiers octets au type déclaré ; un désaccord est refusé. Les svg, html, xml, scripts, archives et exécutables sont toujours refusés : un contenu actif ne doit pas être servi depuis l'origine de l'application. Deux envois tournent à la fois par base. Un même contenu envoyé deux fois n'est stocké qu'une fois.

## Visionneuses {#viewers}

| Visionneuse | Notes |
|---|---|
| PDF | PDF.js 6.5.438, servi par l'application, page par page avec précédent et suivant. Les scripts d'un PDF ne s'exécutent jamais ; pas de tables CJK ni de décodeurs d'image WebAssembly |
| Images et GIF | le décodeur du navigateur |
| Audio et vidéo | lecteurs natifs qui se déplacent par `Range`, sans télécharger tout le fichier |
| 3D | three.js 0.187.0 avec les chargeurs glTF, OBJ et STL et les contrôles d'orbite, la rotation automatique et un bouton de téléchargement ; sans WebGL il montre un lien de téléchargement |

Les visionneuses se chargent depuis l'origine de l'application, jamais depuis le réseau. Une visionneuse pointe vers la route du fichier ; il n'y a pas d'adresse `blob:`. Au verrouillage et à l'effacement, chaque élément de visionneuse est retiré et la page se recharge.

## Sur une base chiffrée ou restreinte {#sealed}

Sur une base scellée, chaque fichier est chiffré à mesure qu'il arrive, sous sa propre clé, par enregistrements de 1 Mio. Aucun fichier temporaire en clair n'est écrit. Un déplacement n'ouvre que les enregistrements nécessaires. Une base restreinte (sensible) complète aussi chaque fichier (Padme, 12 % de plus au plus) : un fichier ne se reconnaît plus à sa taille exacte. Rien n'est mis en cache par le navigateur au-dessus du niveau 0.

Supprimer un fichier d'une base chiffrée ou sensible l'écrase une fois avant de le retirer. Les fichiers qu'aucun enregistrement n'utilise plus sont balayés à l'ouverture de la base.

## Mot de passe de contrainte {#duress}

La réponse `wipe` est aussi rapide qu'un vrai déverrouillage quels que soient les fichiers : le dossier des fichiers est renommé, un dossier vide est créé, et l'ancien est écrasé puis retiré en arrière-plan (un arrêt brutal le laisse au prochain accès). Avec un `decoy`, la région réelle et la région leurre ont d'autres clés et l'usage affiché ne compte jamais l'autre région. Mais les fichiers des deux régions sont dans un même dossier : leurs tailles et dates sont visibles pour qui connaît les deux ; l'application affiche un avis unique avant le premier envoi dans une base qui a un mot de passe de contrainte.

## Limites {#limits}

- Les morceaux en clair d'un fichier passent par les tampons de chaînes de la bibliothèque HTTP, et le pipeline média de la vue web et PDF.js gardent du contenu décodé hors de portée de l'effacement de xnote. Le rechargement au verrouillage est l'atténuation.
- Les dates des fichiers sont visibles. Sur une base chiffrée (pas restreinte), la taille d'un fichier se voit aussi : la taille en clair plus 28 octets par Mio.
- Les mémoires flash, les systèmes de fichiers à copie sur écriture et les instantanés gardent d'anciens blocs après un écrasement.
- Les pages et maillages décodés restent dans la page jusqu'à ce que le verrouillage la recharge.
- Un fichier que personne ne référence encore reste 24 heures avant qu'une purge le retire.
- Un fichier qu'un enregistrement vivant utilise ne peut pas être supprimé seul (`storage.blob_in_use`).
