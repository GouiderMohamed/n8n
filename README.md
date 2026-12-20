# 🫒 Système d'Irrigation Intelligent pour Oliveraie (IoT & IA)

Ce projet propose une solution automatisée en **boucle fermée** permettant d'optimiser l'irrigation des oliviers grâce à l'Internet des Objets (**ESP32**, **MQTT**), l'orchestration (**n8n**), la météorologie (**OpenWeatherMap**), l'intelligence artificielle (**Gemini**) et la persistance de données (**Supabase / PostgreSQL**).

---

## 1. Contexte réel et importance du projet

Dans le bassin méditerranéen — et particulièrement en **Tunisie**, où l'oléiculture occupe une place stratégique sur le plan économique et social — la raréfaction des ressources en eau et le réchauffement climatique accentuent fortement le stress hydrique.

* **Réduction du gaspillage d'eau :** L'irrigation traditionnelle (souvent programmée à l'aveugle) entraîne des pertes importantes par évaporation, drainage excessif ou arrosage avant un épisode de pluie.
* **Soin ciblé des oliviers (*Take care*) :** En croisant l'humidité réelle du sol avec les prévisions de pluie, le système n'arrose que lorsque c'est strictement nécessaire et pour une durée ajustée, évitant à la fois le stress hydrique et l'asphyxie racinaire.

---

## 2. Architecture globale du pipeline

```text
[ESP32 : Capteurs / Simulation]
          │
          │  JSON sur 'oliveraie/esp32/data'
          ▼
[Broker MQTT : broker.hivemq.com:1883]
          │
          ▼
[Workflow n8n : MQTT Trigger → OpenWeatherMap → Gemini AI]
          │
          ├──► MQTT Publish ('oliveraie/esp32/cmd') ──► [ESP32 : Relais & LEDs ON/OFF]
          │
          ├──► [Supabase / PostgreSQL : table public.irrigation_logs]
          │
          └──► [Notification Email HTML avec raisonnement IA]
```

### Démonstration vidéo
* **Vidéo de démonstration :** [demo.mp4](demo.mp4)

---

## 3. Flux et format des données

### A. Données publiées vers n8n (`ESP32` ou script Python)
* **Broker / Port :** `broker.hivemq.com:1883`
* **Topic MQTT :** `oliveraie/esp32/data`
* **Payload JSON :**

```json
{
  "humidite_sol": 28.5,
  "temp_sol": 26.2,
  "zone": "Parcelle_A_Oliviers"
}
```

### B. Commande retournée vers l'ESP32 (`n8n` → `ESP32`)
* **Topic MQTT :** `oliveraie/esp32/cmd`
* **Payload JSON :**

```json
{
  "action": "ON",
  "duree_min": 5
}
```

À la réception, l'ESP32 parse la commande avec `ArduinoJson`, déclenche le relais et maintient la **LED ON** allumée de manière non bloquante (`millis()`) pendant `duree_min` minutes, puis repasse automatiquement à l'état **OFF**.

---

## 4. Détail du workflow n8n

| Étape | Nœud n8n | Rôle exact |
| :---: | :--- | :--- |
| **1** | **MQTT Trigger** | Écoute `oliveraie/esp32/data` sur `broker.hivemq.com:1883` et déclenche le flux. |
| **2** | **OpenWeatherMap** | Récupère la probabilité de pluie et les conditions météo locales. |
| **3** | **Gemini AI** | Analyse l'état du sol et la météo, puis retourne un JSON (`action`, `duree_min`, `raisonnement_ia`). |
| **4** | **MQTT Publish** | Envoie la commande (`ON`/`OFF` et durée) sur `oliveraie/esp32/cmd`. |
| **5** | **PostgreSQL / Supabase** | Archive chaque décision dans la table `public.irrigation_logs`. |
| **6** | **Envoi d'Email** | Envoie un rapport HTML récapitulatif avec le raisonnement de l'IA. |

---

## 5. Base de données Supabase / PostgreSQL

```sql
CREATE TABLE public.irrigation_logs (
    id SERIAL PRIMARY KEY,
    created_at TIMESTAMP DEFAULT CURRENT_TIMESTAMP,
    zone VARCHAR(100) NOT NULL,
    humidite_sol NUMERIC(5, 2),
    temp_sol NUMERIC(5, 2),
    probabilite_pluie NUMERIC(5, 2),
    action_pompe VARCHAR(10),
    duree_min INTEGER,
    raisonnement_ia TEXT
);
```

---

## 6. Matériel et câblage ESP32

Pour le prototype sur table (ESP32 + module relais + 2 LEDs), l'alimentation par câble **USB** suffit. Une alimentation externe sera nécessaire uniquement lors de l'ajout d'une véritable pompe à eau.

| Composant | Broche ESP32 | Comportement |
| :--- | :---: | :--- |
| **Module relais (pompe)** | `GPIO 26` | Activé sur commande `ON` de Gemini, coupé automatiquement après `duree_min`. |
| **LED ON (Verte / Bleue)** | `GPIO 25` (+ 220 Ω) | Allumée fixe quand la pompe est active (`ON`). |
| **LED OFF (Rouge)** | `GPIO 27` (+ 220 Ω) | Allumée fixe quand la pompe est arrêtée (`OFF`). |
| **Capteur d'humidité (futur)** | `GPIO 34` (ADC) | Remplacera la valeur simulée lorsque `MODE_SIMULATION = false`. |

### Bibliothèques Arduino requises
* `PubSubClient` (par Nick O'Leary)
* `ArduinoJson` (par Benoit Blanchon)
* *(Optionnel pour les vrais capteurs)* : `OneWire` et `DallasTemperature` (sonde DS18B20)

---

## 7. Limites actuelles

* **Manque de matériel physique complet :** Les tests de bout en bout ont été réalisés en mode simulation (`MODE_SIMULATION = true`) avec un relais et deux LEDs témoins, sans déploiement sur une pompe réelle ni capteurs de sol enterrés.
* **Contraintes de temps :** Le calibrage terrain sur plusieurs cycles saisonniers ainsi que l'intégration d'une alimentation solaire autonome n'ont pas encore pu être effectués.

---

## 8. Perspectives d'évolution

* **Architecture multi-agents IA :** Décomposer la prise de décision en plusieurs agents spécialisés (un agent météorologique, un agent agronomique dédié aux besoins spécifiques de l'olivier, un agent de gestion de l'eau et des réservoirs, et un agent de supervision/alertes).
* **Déploiement matériel complet :** Intégration de capteurs d'humidité capacitifs, de sondes de température DS18B20, d'électrovannes/pompes avec alimentation externe, boîtier étanche IP65 et alimentation solaire.
* **Tableau de bord de suivi :** Création d'une interface web connectée à Supabase pour visualiser l'historique hydrique et les économies d'eau réalisées.