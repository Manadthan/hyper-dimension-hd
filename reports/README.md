# Rapports générés

`scripts/analyze.sh` et `python3 -m tracing` écrivent ici leurs résultats. Git les ignore : ils dérivent de la ROM, et
`disasm/` en contient le code. Ne les diffusez pas.

| Fichier | Contenu |
|---|---|
| `report.md`, `rom_info.json` | Identification, vecteurs, couverture, points non résolus |
| `memory_map.md`, `memory_map.json` | Espace d'adressage, contenu de chaque banque, DMA à source constante |
| `code_regions.json`, `data_regions.json` | Plages de code (CPU, confiance) et de données (contenu ; entropie si inconnu) |
| `interrupt_vectors.json` | Vecteurs en ROM et vecteurs écrits dans les registres du SA-1 |
| `coprocessor.json` | Super MMC, registres SA-1 utilisés, cases d'I-RAM communes aux deux CPU |
| `dispatch_tables.json`, `symbols.csv` | Tables de pointeurs et routines |
| `unresolved.json` | Ce que le traceur n'a pas pu suivre |
| `disasm/*.asm` | Désassemblage annoté, un fichier par processeur |
| `traces/<scénario>/` | Code exécuté, accès mémoire, DMA, état du jeu à chaque trame, captures d'écran |
| `execution.md`, `execution.json` | Traces confrontées à l'analyse, durée des commandes du SA-1, règles vérifiées |
| `routines.csv` | Chaque routine : nom, domaine, appels, part du temps, appelants observés |
