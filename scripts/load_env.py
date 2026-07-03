from pathlib import Path

Import("env")

root = Path(env["PROJECT_DIR"])
dotenv = root / ".env"

if not dotenv.exists():
    raise SystemExit("Missing .env with ACCESS_TOKEN=...")

values = {}
for line in dotenv.read_text().splitlines():
    line = line.strip()
    if not line or line.startswith("#") or "=" not in line:
        continue
    key, value = line.split("=", 1)
    values[key.strip()] = value.strip().strip("\"'")

token = values.get("ACCESS_TOKEN")
if not token:
    raise SystemExit("Missing ACCESS_TOKEN in .env")

escaped = token.replace("\\", "\\\\").replace('"', '\\"')
env.Append(CPPDEFINES=[("DEVICE_ACCESS_TOKEN", f'\\"{escaped}\\"')])

for key in ("WIFI_SSID", "WIFI_PASSWORD", "DEVICE_DEVELOPER_ID"):
    value = values.get(key)
    if value:
        escaped = value.replace("\\", "\\\\").replace('"', '\\"')
        env.Append(CPPDEFINES=[(key, f'\\"{escaped}\\"')])

developer_id = values.get("DEVELOPER_ID")
if developer_id:
    escaped = developer_id.replace("\\", "\\\\").replace('"', '\\"')
    env.Append(CPPDEFINES=[("DEVICE_DEVELOPER_ID", f'\\"{escaped}\\"')])
