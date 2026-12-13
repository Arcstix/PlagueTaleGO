# Niagara AI Bridge — créer et modifier des Niagara Systems par commandes IA

Deux pièces :

```
Claude (Code / Desktop)  ──MCP──▶  MCP/niagara_mcp.py  ──HTTP 127.0.0.1:30110──▶  Plugin NiagaraAIBridge (éditeur UE 5.8)
```

- **Le plugin** (ce dossier) éditeur Unreal (C++). Il pilote Niagara avec les mêmes view-models que
  l'éditeur Niagara (la pile de modules) : ajout d'émetteurs, de modules, valeurs d'inputs, dynamic inputs,
  liens vers des paramètres User, renderers, propriétés, compilation, sauvegarde.
- **`MCP/`** : serveur MCP (Python) qui expose ces actions comme outils pour Claude.

Testé sur UE 5.8.4 : compilation du plugin, puis 34 commandes exécutées dans l'éditeur, puis un client MCP réel
de bout en bout (HTTP inclus).

## Installation

### 1. Plugin Unreal
1. Le plugin est dans `Plugins/NiagaraAIBridge` : il est activé automatiquement.
2. Ouvre le projet. Les binaires sont ignorés par Git : chez les coéquipiers, le plugin se compile avec le projet (comme `Source/`).
   (Si tu changes de version du moteur ou modifies le code, supprime `Binaries/` et laisse Unreal recompiler ;
   Visual Studio 2022 avec « Développement de jeux en C++ » est alors requis.)
3. Dans le log de sortie tu dois voir :
   `LogNiagaraAIBridge: Niagara AI Bridge listening on http://127.0.0.1:30110/niagara`

Le plugin active aussi *Python Editor Script Plugin* (pour l'outil `execute_python`).

### 2. Serveur MCP
```powershell
python -m venv $HOME\.niagara-ai-bridge\venv
& $HOME\.niagara-ai-bridge\venv\Scripts\pip.exe install -r Plugins\NiagaraAIBridge\MCP\requirements.txt
```

### 3. Brancher Claude
**Claude Code** (depuis la racine du projet) :
```powershell
claude mcp add --scope user niagara -- "$HOME\.niagara-ai-bridge\venv\Scripts\python.exe" "$PWD\Plugins\NiagaraAIBridge\MCP\niagara_mcp.py"
```

**Claude Desktop** : dans `claude_desktop_config.json` :
```json
{
  "mcpServers": {
    "niagara": {
      "command": "C:\\Users\\<toi>\\.niagara-ai-bridge\\venv\\Scripts\\python.exe",
      "args": ["C:\\chemin\\vers\\PlagueTaleGO\\Plugins\\NiagaraAIBridge\\MCP\\niagara_mcp.py"]
    }
  }
}
```

Unreal doit être ouvert pendant que tu parles à Claude.

## Exemples de demandes
- « Crée `/Game/FX/NS_Etincelles` à partir du template Fountain, 300 particules/s, couleur orange exposée en
  paramètre User, ajoute du Curl Noise, compile et place-le dans le niveau. »
- « Dans NS_Feu, passe l'émetteur Flammes en GPU avec des bounds fixes de 500 unités. »
- « Décris NS_Explosion et rends la durée de vie aléatoire entre 0,5 et 1,5 s. »

## Outils disponibles
| Outil | Rôle |
|---|---|
| `ping`, `niagara_guide` | Vérifier la connexion ; guide (chemins de modules, formats de valeurs) |
| `list_assets` | Chercher systems, emitters, modules, dynamic inputs, materials, textures, meshes |
| `create_system`, `duplicate_asset` | Créer un système (avec templates d'émetteurs) ou en copier un |
| `describe_system` | Structure complète : émetteurs, étapes, modules, inputs (type, mode, valeur), renderers, params User |
| `add_emitter`, `remove_emitter`, `rename_emitter`, `set_emitter_enabled` | Gestion des émetteurs |
| `add_module`, `remove_module`, `set_module_enabled` | Gestion des modules de la pile |
| `set_module_input` | Valeur, lien (`User.X`), dynamic input, expression HLSL, asset, propriétés de data interface, reset |
| `set_user_parameter`, `remove_user_parameter` | Paramètres User (exposés au Blueprint/C++) |
| `add_renderer`, `remove_renderer` | Sprite, mesh, ribbon, light, component, decal, volume |
| `get_properties`, `set_property` | Propriétés du système, d'un émetteur (SimTarget, bounds…) ou d'un renderer (Material…) |
| `compile`, `save`, `open_editor`, `spawn_in_level` | Compiler (avec erreurs), sauvegarder, ouvrir, placer dans le niveau |
| `batch` | Plusieurs commandes d'un coup |
| `execute_python` | Échappatoire : Python dans l'éditeur |

## Utiliser sans IA (Python dans Unreal)
```python
import json, unreal
r = unreal.NiagaraAIBridgeLibrary.execute_command(json.dumps({"command": "describe_system", "params": {"system": "/Game/FX/NS_Fire"}}))
print(json.loads(r))
```

## Sécurité
- Le serveur n'écoute que sur `localhost` (réglage par défaut du module HTTPServer d'Unreal).
- Chaque requête doit porter l'en-tête `X-Niagara-AI`, ce qui empêche une page web de l'appeler en douce.
- `execute_python` exécute du code arbitraire dans l'éditeur : c'est voulu (pour Claude), mais ne change pas
  l'adresse d'écoute vers le réseau.
- Port différent : variable d'environnement `NIAGARA_AI_PORT` (des deux côtés) ou `-NiagaraAIPort=` au lancement.

## Limites connues
- Les émetteurs *stateless* (lightweight, nouveaux en 5.4+) ne sont pas éditables module par module.
- Pas de création de nouveaux scripts de module ni d'édition de graphe (scratch pads) : on assemble des modules existants.
- Si l'éditeur Niagara du système est ouvert, il est fermé puis rouvert automatiquement à chaque modification.
- Les modifications passent par le système de transactions, mais pense à `save` : rien n'est écrit sur disque sans.
- Plugin compilé et testé pour UE 5.8 ; d'autres versions demandent probablement des retouches de l'API Niagara.
