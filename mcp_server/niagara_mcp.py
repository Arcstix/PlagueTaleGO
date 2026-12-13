"""
Niagara AI Bridge — MCP server.

Exposes the NiagaraAIBridge Unreal editor plugin (HTTP on 127.0.0.1:30110) as MCP tools,
so Claude (Claude Code, Claude Desktop) or any MCP client can create and edit Niagara systems.

Run:  python niagara_mcp.py          (stdio transport, launched by the MCP client)
Env:  NIAGARA_AI_HOST (default 127.0.0.1), NIAGARA_AI_PORT (default 30110)
"""

from __future__ import annotations

import json
import os
import urllib.error
import urllib.request
from typing import Any, Optional

from mcp.server.fastmcp import FastMCP

HOST = os.environ.get("NIAGARA_AI_HOST", "127.0.0.1")
PORT = int(os.environ.get("NIAGARA_AI_PORT", "30110"))
URL = f"http://{HOST}:{PORT}/niagara"
TIMEOUT = float(os.environ.get("NIAGARA_AI_TIMEOUT", "300"))

GUIDE = """
# Niagara AI Bridge — working guide

## Workflow
1. `ping` to check the editor is reachable.
2. Create: `create_system` (optionally with emitter templates) or `duplicate_asset` from an existing NS_.
3. Inspect: `describe_system` — ALWAYS read it before editing; module and input names come from it.
4. Edit: `add_module`, `set_module_input`, `set_user_parameter`, `add_renderer`, `set_property`...
5. `compile` (read errors!), then `save`. `spawn_in_level` / `open_editor` to look at it.

## Stages
SystemSpawn, SystemUpdate (emitter = "" or "System"), EmitterSpawn, EmitterUpdate, ParticleSpawn, ParticleUpdate.
Module order matters: forces must run before "Solve Forces and Velocity"; use `index` in add_module.

## Emitter templates (good starting points)
/Niagara/DefaultAssets/Templates/Emitters/  Minimal, Fountain, SimpleSpriteBurst, OmnidirectionalBurst,
DirectionalBurst, ConfettiBurst, BlowingParticles, HangingParticulates, SingleLoopingParticle,
UpwardMeshBurst, LocationBasedRibbon, DynamicBeam, StaticBeam, RecycleParticlesInView

## Common modules (module_script for add_module)
- Emitter: /Niagara/Modules/Emitter/SpawnRate, /Niagara/Modules/Emitter/SpawnBurst_Instantaneous
- Spawn: /Niagara/Modules/Spawn/Initialization/V2/InitializeParticle, /Niagara/Modules/Spawn/Location/V2/ShapeLocation,
  /Niagara/Modules/Spawn/Velocity/AddVelocity, /Niagara/Modules/Spawn/Velocity/AddVelocityInCone
- Update: /Niagara/Modules/Update/Forces/GravityForce, /Niagara/Modules/Update/Forces/Drag,
  /Niagara/Modules/Update/Forces/V2/CurlNoiseForce, /Niagara/Modules/Update/Forces/V2/PointAttractionForce,
  /Niagara/Modules/Update/Velocity/VortexVelocity, /Niagara/Modules/Update/Color/ScaleColor,
  /Niagara/Modules/Update/Size/ScaleSpriteSize, /Niagara/Modules/Update/Orientation/SpriteRotationRate,
  /Niagara/Modules/Update/SubUV/SubUVAnimation, /Niagara/Modules/Update/Lifetime/ParticleState,
  /Niagara/Modules/Collision/Collision, /Niagara/Modules/Solvers/SolveForcesAndVelocity
Use `list_assets(type="module", filter="...")` to find others.

## Dynamic inputs (set_module_input dynamic_input=...)
/Niagara/DynamicInputs/UniformRange/UniformRangedFloat, .../UniformRangedVector, .../UniformRangedLinearColor,
/Niagara/DynamicInputs/ValueFromCurve/ColorFromCurve ... After setting one, `describe_system` again: its own
inputs appear as "Parent/Child" (e.g. "Lifetime/Minimum").

## Values for set_module_input / set_user_parameter
float: 2.5 | int: 3 | bool: true | vec3/position: [0,0,500] | color: [1,0.3,0,1] | enum: "Sphere" (name).
Linking: link="User.MyColor" (input must match the parameter type). HLSL: expression="Particles.Age * 2".
Data interface properties: di_properties={"PropertyName": "UE text"}.

## set_property (UE text format)
Target: system (no emitter), emitter data (emitter=...), renderer (emitter=..., renderer_index=N).
Examples: SimTarget="GPUComputeSim", bLocalSpace=True, CalculateBoundsMode="Fixed",
FixedBounds="(Min=(X=-500,Y=-500,Z=-500),Max=(X=500,Y=500,Z=500))",
renderer Material="/Game/FX/M_Spark.M_Spark", Alignment="VelocityAligned".
Use `get_properties` to see names and current values.
""".strip()

mcp = FastMCP("niagara", instructions=GUIDE)


class BridgeError(RuntimeError):
    pass


def call(command: str, params: Optional[dict[str, Any]] = None) -> Any:
    body = json.dumps({"command": command, "params": params or {}}).encode("utf-8")
    request = urllib.request.Request(
        URL,
        data=body,
        method="POST",
        headers={"Content-Type": "application/json", "X-Niagara-AI": "1"},
    )
    try:
        with urllib.request.urlopen(request, timeout=TIMEOUT) as response:
            payload = json.loads(response.read().decode("utf-8"))
    except urllib.error.URLError as exc:
        raise BridgeError(
            f"Cannot reach Unreal at {URL} ({exc}). Is the editor open with the NiagaraAIBridge plugin enabled?"
        ) from exc
    if not payload.get("ok"):
        detail = payload.get("error", "unknown error")
        if "result" in payload:
            detail += "\n" + json.dumps(payload["result"], indent=1)
        raise BridgeError(detail)
    return payload.get("result", {})


def clean(params: dict[str, Any]) -> dict[str, Any]:
    return {k: v for k, v in params.items() if v is not None}


# --------------------------------------------------------------------------------------------- tools


@mcp.tool()
def ping() -> Any:
    """Check that the Unreal editor and the NiagaraAIBridge plugin are reachable."""
    return call("ping")


@mcp.tool()
def niagara_guide() -> str:
    """Return the working guide: stages, common module/template paths, value formats."""
    return GUIDE


@mcp.tool()
def list_assets(type: str = "system", filter: Optional[str] = None, path: Optional[str] = None, limit: int = 100) -> Any:
    """List assets from the asset registry.
    type: system | emitter | module | dynamic_input | script | material | material_instance | texture | static_mesh.
    filter: substring of the name/path. path: package path prefix (e.g. /Game/FX). Modules default to /Niagara/Modules."""
    return call("list_assets", clean({"type": type, "filter": filter, "path": path, "limit": limit}))


@mcp.tool()
def create_system(path: str, emitters: Optional[list[dict[str, str]]] = None) -> Any:
    """Create a new Niagara System asset, e.g. path="/Game/FX/NS_Fire".
    emitters: optional list of {"template": "/Niagara/DefaultAssets/Templates/Emitters/Fountain", "name": "Sparks"}."""
    return call("create_system", clean({"path": path, "emitters": emitters}))


@mcp.tool()
def duplicate_asset(source: str, destination: str) -> Any:
    """Duplicate any asset (e.g. an existing NS_ system to use as a starting point)."""
    return call("duplicate_asset", {"source": source, "destination": destination})


@mcp.tool()
def describe_system(system: str, emitter: Optional[str] = None, include_inputs: bool = True) -> Any:
    """Full structure of a system: user parameters, system stages, emitters, their stages, modules,
    module inputs (name, type, mode, value) and renderers. Pass emitter to limit output to one emitter
    ("System" for the system stack only). Call this before editing."""
    return call("describe_system", clean({"system": system, "emitter": emitter, "include_inputs": include_inputs}))


@mcp.tool()
def add_emitter(system: str, emitter_asset: str, name: Optional[str] = None) -> Any:
    """Add an emitter (template or NE_ asset) to a system, optionally renaming it."""
    return call("add_emitter", clean({"system": system, "emitter_asset": emitter_asset, "name": name}))


@mcp.tool()
def remove_emitter(system: str, emitter: str) -> Any:
    """Remove an emitter from a system."""
    return call("remove_emitter", {"system": system, "emitter": emitter})


@mcp.tool()
def rename_emitter(system: str, emitter: str, new_name: str) -> Any:
    """Rename an emitter inside a system."""
    return call("rename_emitter", {"system": system, "emitter": emitter, "new_name": new_name})


@mcp.tool()
def set_emitter_enabled(system: str, emitter: str, enabled: bool) -> Any:
    """Enable or disable an emitter."""
    return call("set_emitter_enabled", {"system": system, "emitter": emitter, "enabled": enabled})


@mcp.tool()
def add_module(system: str, stage: str, module_script: str, emitter: Optional[str] = None,
               index: Optional[int] = None, name: Optional[str] = None) -> Any:
    """Add a module script to a stage. stage: SystemSpawn | SystemUpdate | EmitterSpawn | EmitterUpdate |
    ParticleSpawn | ParticleUpdate. emitter: emitter name (omit for System stages).
    index: position in the stage (omit = end). Returns the module's unique name for later calls."""
    return call("add_module", clean({"system": system, "stage": stage, "module_script": module_script,
                                     "emitter": emitter, "index": index, "name": name}))


@mcp.tool()
def remove_module(system: str, module: str, emitter: Optional[str] = None, stage: Optional[str] = None) -> Any:
    """Delete a module from a stack (module = name or display name from describe_system)."""
    return call("remove_module", clean({"system": system, "module": module, "emitter": emitter, "stage": stage}))


@mcp.tool()
def set_module_enabled(system: str, module: str, enabled: bool, emitter: Optional[str] = None,
                       stage: Optional[str] = None) -> Any:
    """Enable or disable a module."""
    return call("set_module_enabled", clean({"system": system, "module": module, "enabled": enabled,
                                             "emitter": emitter, "stage": stage}))


@mcp.tool()
def set_module_input(system: str, module: str, input: str, emitter: Optional[str] = None, stage: Optional[str] = None,
                     value: Any = None, link: Optional[str] = None, dynamic_input: Optional[str] = None,
                     expression: Optional[str] = None, asset: Optional[str] = None,
                     di_properties: Optional[dict[str, Any]] = None, reset: Optional[bool] = None) -> Any:
    """Set one module input. Give exactly one of:
    value (float 2.5 | int | bool | [x,y,z] | color [r,g,b,a] | enum name | UE text),
    link (parameter name, e.g. "User.FireColor"), dynamic_input (script path, e.g.
    /Niagara/DynamicInputs/UniformRange/UniformRangedFloat), expression (HLSL), asset (object path),
    di_properties ({"Prop": value} on a data-interface input), reset=true.
    Nested inputs of a dynamic input use "Parent/Child" names."""
    return call("set_module_input", clean({
        "system": system, "module": module, "input": input, "emitter": emitter, "stage": stage,
        "value": value, "link": link, "dynamic_input": dynamic_input, "expression": expression,
        "asset": asset, "di_properties": di_properties, "reset": reset,
    }))


@mcp.tool()
def set_user_parameter(system: str, name: str, value: Any = None, type: Optional[str] = None) -> Any:
    """Create or update a User parameter (exposed to Blueprint/C++). type (needed when creating):
    float | int | bool | vec2 | vec3 | vec4 | color | position | quat."""
    return call("set_user_parameter", clean({"system": system, "name": name, "value": value, "type": type}))


@mcp.tool()
def remove_user_parameter(system: str, name: str) -> Any:
    """Delete a User parameter."""
    return call("remove_user_parameter", {"system": system, "name": name})


@mcp.tool()
def add_renderer(system: str, emitter: str, type: str) -> Any:
    """Add a renderer to an emitter. type: sprite | mesh | ribbon | light | component | decal | volume."""
    return call("add_renderer", {"system": system, "emitter": emitter, "type": type})


@mcp.tool()
def remove_renderer(system: str, emitter: str, renderer_index: int) -> Any:
    """Remove a renderer by index (see describe_system)."""
    return call("remove_renderer", {"system": system, "emitter": emitter, "renderer_index": renderer_index})


@mcp.tool()
def get_properties(system: str, emitter: Optional[str] = None, renderer_index: Optional[int] = None) -> Any:
    """List editable properties and current values (UE text) of the system (no emitter),
    of an emitter's settings (emitter), or of a renderer (emitter + renderer_index)."""
    return call("get_properties", clean({"system": system, "emitter": emitter, "renderer_index": renderer_index}))


@mcp.tool()
def set_property(system: str, property: str, value: Any, emitter: Optional[str] = None,
                 renderer_index: Optional[int] = None) -> Any:
    """Set a reflected property from UE text (nested structs with dots, e.g. "FixedBounds.Max").
    Target as in get_properties. Examples: SimTarget="GPUComputeSim", bLocalSpace=True,
    Material="/Game/FX/M_Spark.M_Spark"."""
    return call("set_property", clean({"system": system, "property": property, "value": value,
                                       "emitter": emitter, "renderer_index": renderer_index}))


@mcp.tool()
def compile(system: str, force: bool = False) -> Any:
    """Compile the system, wait, and return per-script status with errors and warnings."""
    return call("compile", {"system": system, "force": force})


@mcp.tool()
def save(system: str) -> Any:
    """Save the system asset to disk."""
    return call("save", {"system": system})


@mcp.tool()
def open_editor(system: str) -> Any:
    """Open the system in the Niagara editor so the user can see it."""
    return call("open_editor", {"system": system})


@mcp.tool()
def spawn_in_level(system: str, location: Optional[list[float]] = None, rotation: Optional[list[float]] = None,
                   label: Optional[str] = None) -> Any:
    """Place the system in the open level. location [x,y,z]; rotation [pitch,yaw,roll]."""
    return call("spawn_in_level", clean({"system": system, "location": location, "rotation": rotation, "label": label}))


@mcp.tool()
def batch(commands: list[dict[str, Any]]) -> Any:
    """Run several bridge commands in one round trip, stopping at the first failure.
    commands: [{"command": "set_module_input", "params": {...}}, ...] (command names = tool names)."""
    return call("batch", {"commands": commands})


@mcp.tool()
def execute_python(code: str) -> Any:
    """Escape hatch: run Python in the Unreal editor (the `unreal` module) and return its printed output.
    Use only for things the other tools cannot do."""
    return call("execute_python", {"code": code})


@mcp.resource("niagara://guide")
def guide_resource() -> str:
    """Working guide for the Niagara tools."""
    return GUIDE


if __name__ == "__main__":
    mcp.run()
