import json, urllib.request

URL = "http://127.0.0.1:8000/mcp"

def get_sid():
    body = json.dumps({"jsonrpc": "2.0", "id": 1, "method": "initialize",
        "params": {"protocolVersion": "2024-11-05", "capabilities": {},
                   "clientInfo": {"name": "opencode", "version": "1.0"}}}).encode()
    req = urllib.request.Request(URL, data=body, headers={"Content-Type": "application/json"})
    with urllib.request.urlopen(req, timeout=10) as resp:
        return resp.headers.get("Mcp-Session-Id")

def mcp_call(params):
    sid = get_sid()
    body = json.dumps({"jsonrpc": "2.0", "id": 1, "method": "tools/call", "params": params}).encode()
    req = urllib.request.Request(URL, data=body, headers={
        "Content-Type": "application/json",
        "Mcp-Session-Id": sid
    })
    try:
        with urllib.request.urlopen(req, timeout=60) as resp:
            return resp.read().decode("utf-8")
    except urllib.error.HTTPError as e:
        return f"HTTP ERROR {e.code}: {e.read().decode()}"
    except Exception as e:
        return f"ERROR: {e}"

def call_tool(toolset, tool, args):
    return mcp_call({
        "name": "call_tool",
        "arguments": {"toolset_name": toolset, "tool_name": tool, "arguments": args}
    })

STS = "editor_toolset.toolsets.static_mesh.StaticMeshTools"

mesh_ref = "/Game/IoA/Items/Meshes/SM_Jangada_Aprimorada_Detalhada.SM_Jangada_Aprimorada_Detalhada"
mat_ref = "/Game/IoA/Items/Meshes/M_Jangada.M_Jangada"

# Atribuir material a ambos os slots
for slot in ["Madeira_Jangada", "Vela_Jangada"]:
    print(f"=== Atribuir M_Jangada ao slot {slot} ===")
    result = call_tool(STS, "set_material", {
        "mesh": {"refPath": mesh_ref},
        "slot_name": slot,
        "material": {"refPath": mat_ref}
    })
    print(result)
    print()
