# Subir los Shorts a tu canal (en tu PC)

El script sube los videos de `videos/` a TU canal con la API oficial de YouTube. Todo corre en tu PC: tus credenciales nunca salen de ahí.

## Qué tienes que saber antes
- Se suben como **privados** (o **programados** si usas `--start`). Después los publicas en YouTube Studio.
  Los proyectos de API nuevos sin auditoría de YouTube no pueden subir videos públicos directamente. Revisa la documentación oficial por si cambió.
- Cuota por defecto: unas **6 subidas al día** (cada una cuesta 1 600 de 10 000 unidades).
- **Nunca subas `client_secret.json` ni `token.json` a GitHub** (el repo es público). Ya están en `.gitignore`.
- No lo he probado contra YouTube, solo la lógica con `--dry-run`. Si algo falla, copia el error y me lo pasas.

## Pasos (solo la primera vez)
1. Instala Python 3.10 o más nuevo desde python.org (marca "Add python.exe to PATH").
2. Descarga este repo sin cuenta de GitHub: `https://github.com/tujefeoficial-oss/BugfixedHL-Rebased-xash3d/archive/refs/heads/videos.zip`, descomprímelo y entra a la carpeta `uploader`.
3. Credenciales de Google:
   - Entra a https://console.cloud.google.com y crea un proyecto.
   - "APIs y servicios" > "Biblioteca" > activa **YouTube Data API v3**.
   - "Pantalla de consentimiento OAuth": tipo **Externo**; agrega tu correo como **usuario de prueba**.
   - "Credenciales" > "Crear credenciales" > **ID de cliente OAuth** > tipo **Aplicación de escritorio**. Descarga el JSON y guárdalo en esta carpeta como `client_secret.json`.
4. En una consola (cmd) dentro de la carpeta `uploader`:
   `pip install google-api-python-client google-auth-oauthlib`

## Usar
```
python upload.py --dry-run
python upload.py --count 3
python upload.py --count 3 --start 2026-12-25T12:00 --every-hours 24
```
La primera vez se abre el navegador para que inicies sesión con la cuenta del canal y aceptes el permiso. Al terminar verás los enlaces. Los videos subidos se anotan en `uploaded.json`.

## Agregar más videos
Pon el `.mp4` en `videos/` y agrega su título y descripción en `videos.json`.
