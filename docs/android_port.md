# Portage Android

Non commencé (phase 8). Le NDK et les outils Android ne sont pas requis avant cette phase.

Contraintes déjà connues :

- La cartouche n'a pas de mémoire sauvegardée : toute sauvegarde sera une fonction nouvelle, hors du mode Classic d'origine.
- Aucune ressource du jeu ne peut être livrée dans l'APK : l'application devra lire la ROM fournie par l'utilisateur.
- Le code partagé (`decomp/`, `engine/`) est en C11 sans dépendance à la plateforme, donc compilable pour ARM64.
