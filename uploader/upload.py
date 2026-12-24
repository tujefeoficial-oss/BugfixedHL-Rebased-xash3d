#!/usr/bin/env python3
"""Sube videos a TU canal de YouTube con la API oficial (YouTube Data API v3).

Uso:
  python upload.py --dry-run                 # solo muestra qué haría
  python upload.py --count 3                 # sube los próximos 3 pendientes (privados)
  python upload.py --count 3 --start 2026-12-25T12:00 --every-hours 24
                                             # los programa: 1 por día desde esa fecha/hora (hora de Caracas)

Los videos se suben PRIVADOS (o programados). Revísalos y publícalos en YouTube Studio.
Los ya subidos se anotan en uploaded.json para no repetirlos.
"""
import argparse, json, os, sys
from datetime import datetime, timedelta, timezone

HERE = os.path.dirname(os.path.abspath(__file__))
SCOPES = ["https://www.googleapis.com/auth/youtube.upload"]
CLIENT = os.path.join(HERE, "client_secret.json")
TOKEN = os.path.join(HERE, "token.json")
DONE = os.path.join(HERE, "uploaded.json")
MAX_PER_DAY = 6  # cuota por defecto: 10 000 unidades / 1 600 por subida


def load_json(path, default):
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    return default


def get_service():
    from google.auth.transport.requests import Request
    from google.oauth2.credentials import Credentials
    from google_auth_oauthlib.flow import InstalledAppFlow
    from googleapiclient.discovery import build

    creds = None
    if os.path.exists(TOKEN):
        creds = Credentials.from_authorized_user_file(TOKEN, SCOPES)
    if not creds or not creds.valid:
        if creds and creds.expired and creds.refresh_token:
            creds.refresh(Request())
        else:
            if not os.path.exists(CLIENT):
                sys.exit("Falta client_secret.json (mira el LEEME.md, paso 3).")
            creds = InstalledAppFlow.from_client_secrets_file(CLIENT, SCOPES).run_local_server(port=0)
        with open(TOKEN, "w", encoding="utf-8") as f:
            f.write(creds.to_json())
    return build("youtube", "v3", credentials=creds)


def upload(yt, item, publish_at):
    from googleapiclient.http import MediaFileUpload

    status = {
        "privacyStatus": "private",
        "selfDeclaredMadeForKids": False,
        "containsSyntheticMedia": True,  # voces generadas por IA
    }
    if publish_at:
        status["publishAt"] = publish_at
    body = {
        "snippet": {
            "title": item["title"][:100],
            "description": item["description"],
            "tags": item.get("tags", []),
            "categoryId": "27",  # Educación
            "defaultAudioLanguage": item.get("language", "es"),
        },
        "status": status,
    }
    media = MediaFileUpload(os.path.join(HERE, item["file"]), mimetype="video/mp4", resumable=True)
    req = yt.videos().insert(part="snippet,status", body=body, media_body=media)
    resp = None
    while resp is None:
        st, resp = req.next_chunk()
        if st:
            print(f"  {int(st.progress() * 100)}%")
    return resp["id"]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--count", type=int, default=3, help="cuántos subir ahora (máx. %d)" % MAX_PER_DAY)
    ap.add_argument("--start", help="programar: fecha/hora local, ej. 2026-12-25T12:00")
    ap.add_argument("--every-hours", type=float, default=24, help="separación entre videos programados")
    ap.add_argument("--tz", type=float, default=-4, help="tu zona horaria respecto a UTC (Caracas = -4)")
    ap.add_argument("--dry-run", action="store_true")
    a = ap.parse_args()

    if a.count > MAX_PER_DAY:
        sys.exit(f"Máximo {MAX_PER_DAY} por día por la cuota de la API.")
    videos = load_json(os.path.join(HERE, "videos.json"), [])
    done = load_json(DONE, {})
    pending = [v for v in videos if v["file"] not in done][: a.count]
    if not pending:
        sys.exit("No hay videos pendientes.")

    tz = timezone(timedelta(hours=a.tz))
    base = datetime.fromisoformat(a.start).replace(tzinfo=tz) if a.start else None
    yt = None if a.dry_run else get_service()
    for i, v in enumerate(pending):
        when = (base + timedelta(hours=a.every_hours * i)).isoformat() if base else None
        print(f"[{i + 1}/{len(pending)}] {v['file']}  ->  {v['title']}" + (f"  (programado {when})" if when else ""))
        if a.dry_run:
            continue
        vid = upload(yt, v, when)
        done[v["file"]] = vid
        with open(DONE, "w", encoding="utf-8") as f:
            json.dump(done, f, indent=2)
        print(f"  listo: https://www.youtube.com/watch?v={vid}")


if __name__ == "__main__":
    main()
