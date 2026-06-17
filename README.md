# STM32 FreeRTOS Palletizer Control System

## 🎓 Cadre du Projet & Objectifs
Ce projet a été réalisé dans le cadre de mes études (module **OSTR - Systèmes Temps Réel**). L'objectif principal est de concevoir et d'implémenter le contrôle temps-réel d'un système industriel complexe : un **Palettiseur**, simulé dans l'environnement **RealGames Factory I/O** (modèle avec capteur "butée carton").

Ce travail fait directement suite à un projet mené lors du module **SED (Systèmes à Événements Discrets)**, au cours duquel une première solution de contrôle avait été développée via une implémentation séquentielle mono-tâche. Ce projet marque le passage vers une **architecture multitâche temps réel sous FreeRTOS**, permettant de paralléliser efficacement les processus tout en gérant les contraintes strictes de partage des ressources (liaison série) et de temps de réponse.

---

## 🛠️ Moyens & Spécifications Techniques
* **Matériel :** Carte de développement STMicroelectronics **STM32F072** (Nucleo-64, RAM : 16 KB, Flash : 128 KB).
* **Environnement de Simulation :** Factory I/O connecté au microcontrôleur via une application *Bridge* dédiée (liaison UART).
* **OS Temps Réel :** FreeRTOS.
* **Outils d'Analyse & Métrologie :** Percepio **Tracealyzer** (analyse des traces d'exécution) & STM32CubeIDE.

---

## 🏗️ Architecture Logicielle & Implémentation

Le système a été découpé en plusieurs tâches exécutées en parallèle. Conformément aux exigences du projet, **chaque tâche métier est implémentée sous la forme d'une Machine à États Finies (MEF)**, garantissant un comportement prédictible et robuste. 

La gestion des Entrées/Sorties (E/S) s'appuie sur des fonctions d'envoi et de réception optimisées via la liaison série.

### 🔝 Priorité Haute (Niveau 1)
* **`Task_Read` (MEF) :** Lecture périodique et centralisée de l'état de l'ensemble des capteurs de la scène Factory I/O (cadencée tous les 10 ticks OS) pour maintenir l'état interne du système à jour.
* **`Task_Write` (MEF) :** Écriture et activation immédiate des actionneurs de la simulation dès qu'un ordre est reçu via une file de messages, centralisant l'accès à la ressource critique qu'est le *Bridge* série.

### ⚖️ Priorité Standard (Niveau 2)
* **`vTask_Distrib_P` (MEF) :** Gestion de la distribution initiale de la palette vide et attente de l'évacuation de la palette précédente pour se réactiver.
* **`Distribution Carton` (MEF) :** Commande de l'approvisionnement des cartons par paires et contrôle de la barrière de rétention orange.
* **`vTask_Placement` (MEF) :** Pilotage de la partie supérieure (poussoir, clamp et porte) pour compacter et transférer les cartons sur l'ascenseur.
* **`vTask_PPalette` (MEF) :** Pilotage de l'ascenseur, positionnement précis aux différents étages requis et expulsion de la palette finale chargée.

---
## 💾 Optimisation de la Mémoire (RAM & Heap)
Face à la contrainte matérielle forte du STM32F072 (seulement 16 KB de RAM totale), une étude comparative de l'empreinte mémoire des mécanismes d'IPC (Inter-Process Communication) a été menée pour dimensionner au plus juste le système :

* **Notifications de tâches (0 octet consommé sur la Heap) :** Choisies pour la transmission rapide d'états des capteurs depuis la tâche `Read` (flux principal).
* **Groupes d'Événements / Event Groups (32 octets) :** Utilisés pour la synchronisation générale et les logiques d'inter-blocage entre les différentes MEF.
* **Files de Messages / Message Queues (88 octets) :** Réservées exclusivement aux transferts d'ordres d'actionneurs vers la tâche critique `Write`.

*Bilan :* Le tas (*Heap*) FreeRTOS est stabilisé avec une empreinte d'environ **4,5 KB** sur les 7 KB alloués, éliminant tout risque d'overflow de la RAM.

---

## ⚡ Bilan de Performance & Optimisation Énergétique (Low-Power)
L'analyse des traces d'exécution sous **Tracealyzer** ayant révélé une charge CPU initiale inférieure à 1% (le processeur passant la majorité de son temps en attente d'événements), plusieurs leviers d'optimisation ont été appliqués avec succès :

1. **Baisse de la fréquence d'horloge du CPU :** Réduction de la fréquence de 48 MHz à **8 MHz**, entraînant une baisse de la consommation globale du STM32 de **14,9 mA à 4,4 mA**.
2. **Utilisation du mode Sleep & Idle Hook :** Activation de la directive `configUSE_IDLE_HOOK` dans la configuration de FreeRTOS. La fonction de rebouclage système intègre l'instruction matérielle `__WFI()` (*Wait For Interruption*) :
   ```c
   void vApplicationIdleHook(void) {
       __WFI(); // Mise en veille du CPU jusqu'à la prochaine interruption
   }
