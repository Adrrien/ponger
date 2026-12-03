# Compression de l'état pour un jeu en réseau : Ponger

## 1. Le jeu

Ponger est un beer pong à deux joueurs. Chaque joueur a dix verres disposés en triangle (4, 3, 2, 1). Les joueurs jouent à tour de rôle, le joueur rouge commençant. Pour lancer, on déplace la balle avec les flèches, on maintient la touche Espace pour charger la force, puis on la relâche. Un verre compte seulement si la balle s'arrête dedans. Un verre touché est retiré et rapporte un point. La partie est gagnée quand tous les verres adverses ont disparu.

## 2. Le réseau

Les deux joueurs se connectent en TCP sur le port 5000. Le premier ordinateur lance `ponger host` et attend. Le second lance `ponger join <ip>` avec l'adresse du premier. L'hôte joue les rouges, celui qui rejoint joue les bleus.

Un seul joueur agit à la fois. Pendant son tour, le joueur actif envoie à chaque image un message contenant la position de la balle, un booléen indiquant si elle est arrêtée, et le numéro du verre touché (-1 si aucun). L'autre ordinateur affiche la balle à la position reçue. Quand la balle est arrêtée, il applique le même résultat.

Le résultat est calculé une seule fois, par celui qui lance. Il décide quel verre est touché et l'envoie à l'adversaire. Ce choix a été fait après un bug : chaque ordinateur recalculait le gagnant à partir de la position de la balle, et les deux pouvaient afficher des résultats différents. Avec un seul calcul, les deux écrans restent identiques.

## 3. Les techniques de compression étudiées

L'objectif est de réduire la taille des snapshots, c'est-à-dire de l'état du jeu envoyé par le serveur plusieurs fois par seconde. Les techniques s'empilent : chacune ajoute une étape à la précédente.

**Envoi naïf (référence).** Chaque entité est envoyée telle quelle : un identifiant et trois floats, soit 16 octets. Le coût est proportionnel au nombre d'entités.

**Quantification et bit packing.** Un float est converti en entier sur une grille fixe, q = round(v / max × (2^bits − 1)). On utilise 14 bits pour x, 13 pour y et 9 pour l'angle. Chaque valeur est écrite avec exactement son nombre de bits, sans arrondir à l'octet. La perte de précision reste petite par rapport à la taille de l'écran.

**Delta.** On ne compare plus à zéro mais au dernier snapshot que le client a confirmé. Chaque entité prend un bit pour indiquer si elle a changé. Un petit déplacement est envoyé comme une différence sur 8 bits, sinon on envoie la valeur complète. Le serveur ne compresse que par rapport à un état que le client a bien reçu : si un paquet se perd, le client reste cohérent.

**Huffman.** Les octets les plus fréquents reçoivent des codes courts. L'arbre est construit en fusionnant à chaque étape les deux symboles les moins fréquents. La table est fixe et connue du serveur et des clients, donc elle n'est jamais envoyée.

**Filtrage par pertinence.** Le serveur n'envoie que les entités proches du client, ici à moins de 300 px. Les entités éloignées ne sont pas visibles, donc ne pas les envoyer ne change pas ce que le joueur voit.

## 4. Mesures

Résultats pour 100 entités, 30 Hz et 5 % de perte de paquets, mesurés avec `ponger bench` sur Windows (MinGW, Release) :

| Méthode | Débit par client (kbit/s) | Encodage (µs) | Décodage (µs) | Erreur moyenne (px) | Erreur max (px) |
|---|---|---|---|---|---|
| Naïf | 385,0 | 0,2 | 0,2 | 0 | 0 |
| Quantification + bit packing | 108,7 | 7,0 | 3,6 | 0,0314 | 0,0586 |
| + Delta | 43,6 | 3,7 | 2,5 | 0,0314 | 0,0586 |
| + Huffman | 43,2 | 11,9 | 8,3 | 0,0314 | 0,0586 |
| + Filtrage | 15,8 | 6,3 | 4,3 | 0,0319 | 0,0586 |

Aucune désynchronisation n'est apparue sur l'ensemble des scénarios testés, y compris à 20 % de perte.

Le benchmark fait aussi varier le nombre d'entités (10, 100, 1000), la fréquence d'envoi (10, 20, 30, 60 Hz) et le taux de perte (0, 5, 20 %), en ne changeant qu'un paramètre à la fois. Les résultats complets sont dans le fichier `benchmark.csv`, et les graphiques dans le dossier `graphs/` du dépôt.

Remarques sur ces chiffres :
- Le gain le plus important vient de la quantification et du bit packing (environ 3,5 fois moins de données).
- Le delta divise encore le débit par deux et demi.
- Huffman apporte presque rien (43,6 → 43,2 kbit/s) : les données déjà compactées ressemblent à du bruit, donc les octets fréquents ne se distinguent pas beaucoup.
- Le filtrage réduit fortement le débit, mais il dépend de la disposition des entités : avec des entités plus proches, il serait moins efficace.
- Les temps de compression restent de l'ordre de la microseconde par snapshot, très en dessous de la période d'envoi (33 ms à 30 Hz).

## 5. Comparaison selon la taille du problème

Le même benchmark a été lancé pour trois tailles : petit (S = 10 entités), moyen (M = 100) et grand (L = 1000). Les chiffres ci-dessous viennent de `benchmark.csv`, avec 5 % de perte et sans altération.

| Taille | Naïf | Quantification | + Delta | + Filtrage | + Huffman |
|---|---|---|---|---|---|
| S (10) | 39,4 | 11,5 | 5,3 | 2,8 | 5,3 |
| M (100) | 385,0 | 108,7 | 43,6 | 15,8 | 43,2 |
| L (1000) | 3841,0 | 1080,7 | 424,9 | 140,9 | 415,9 |

Débit par client en kbit/s. Les temps de calcul sont dans le graphique `graphs/4_temps.png`.

Ce qui en ressort :
- **Petit problème** : le naïf consomme peu (39 kbit/s pour quatre clients). Le gain des techniques (environ 36 kbit/s) ne justifie pas leur complexité.
- **Problème moyen** : la quantification et le delta divisent le débit par 9 environ. Le filtrage le divise encore par deux, mais il dépend de la distance entre les entités et les clients.
- **Grand problème** : le naïf atteint 3,8 Mbit/s par client, ce qui n'est pas envisageable. Il faut quantification, delta et filtrage. Huffman n'apporte presque rien (415,9 contre 424,9 kbit/s) et coûte environ 140 µs par snapshot : on peut s'en passer.

## 6. Altération des données

Le benchmark altère 2 % des paquets reçus : un bit est inversé au hasard. Chaque méthode est testée sans CRC, puis avec un CRC-32 ajouté à chaque paquet. Un paquet dont le CRC ne correspond pas est rejeté et n'est pas acquitté, comme une perte.

Le client applique aussi un **débruitage** : il n'affiche une position que si elle est plausible (dans le monde, angle entre 0 et 360). Une valeur absurde est ignorée et la position précédente est conservée. Un état est compté comme faux si le client l'affiche à plus de 20 px de la position réelle.

Résultats pour 100 entités, 30 Hz et 5 % de perte :

| Méthode | Sans CRC : états faux (%) | Sans CRC : désynchronisations | Avec CRC : états faux (%) | Avec CRC : paquets rejetés |
|---|---|---|---|---|
| Naïf | 0,00 | 0 | 0,00 | 30 |
| Quantification | 0,01 | 30 | 0,00 | 30 |
| + Delta | 0,13 | 877 | 0,00 | 30 |
| + Huffman | 12,00 | 1043 | 0,00 | 30 |
| + Filtrage | 11,14 | 1021 | 0,02 | 30 |

Le coût du CRC est d'environ 1 kbit/s de plus (4 octets par paquet).

Ce qui se passe, méthode par méthode :
- **Naïf** : chaque paquet est indépendant, donc une altération ne touche qu'un seul snapshot. Un bit inversé dans l'exposant d'un float peut donner une valeur énorme, que le débruitage écarte. Une altération qui reste dans le monde n'est pas détectée et fausse la position jusqu'au paquet suivant.
- **Quantification** : chaque paquet contient l'état complet, donc l'erreur disparaît au paquet suivant.
- **Delta** : une valeur fausse devient la référence du paquet suivant. Le serveur n'envoie que les changements, donc l'erreur reste jusqu'à ce que l'entité bouge. C'est pour cela que le delta a le plus de désynchronisations sans CRC.
- **Huffman** : le code à longueur variable fait que l'erreur décale toute la suite du paquet. Le débit est bon, mais un seul bit altéré fausse 12 % des états.
- **Filtrage** : même problème que le delta, car il repose aussi sur une référence.

Conclusion : le débruitage protège le naïf, mais pas les méthodes qui dépendent d'une référence. Avec le CRC, toutes les méthodes passent à moins de 0,02 % d'états faux et à zéro désynchronisation. Le CRC ne corrige pas le bit altéré : il détecte le paquet, qui est alors traité comme perdu. Une vraie correction demanderait un code correcteur d'erreurs, non implémenté ici.

Le CRC coûte aussi du temps de calcul : pour 1000 entités, le naïf passe d'environ 2 µs à 146 µs par snapshot. Le calcul est bit à bit, une table le rendrait beaucoup plus rapide.

## 7. Recommandations

- **Petit problème** : naïf avec débruitage. C'est le plus simple à expliquer et à déboguer, et il reste correct sous altération dans ces tests. Ajouter le CRC coûte peu et protège si on passe en UDP.
- **Problème moyen** : quantification, delta et CRC. C'est le meilleur compromis entre débit, complexité et robustesse.
- **Grand problème** : quantification, delta, filtrage et CRC, sans Huffman. Le naïf est trop coûteux, et Huffman n'apporte presque rien.

## 8. Limites

Dans le jeu lui-même, seule la balle bouge pendant un tour, et les snapshots ne contiennent qu'une entité. La compression ne sert donc vraiment que dans le banc de test, qui simule un monde à N entités. TCP garantit déjà l'ordre et la livraison des messages, et il détecte déjà les erreurs de transmission : le CRC n'apporte rien tant qu'on reste sur TCP. Il devient utile si on passe à UDP. La perte de paquets et l'altération n'existent que dans la simulation.

## 9. Références

- Huffman, D. A. (1952). *A Method for the Construction of Minimum-Redundancy Codes.* Proceedings of the IRE.
- Frohnmayer, M. et Gift, T. (2000). *The TRIBES Engine Networking Model.*
- Bernier, Y. W. (2001). *Latency Compensating Methods in Client/Server In-game Protocol Design and Optimization.* Game Developers Conference.
- Fiedler, G. *Snapshot Compression* (série Networked Physics, Gaffer on Games).
