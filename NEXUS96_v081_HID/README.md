# NEXUS-96 v0.8.1 — HID Lab Edition

Miniordenador programable inspirado en Unix, para Arduino UNO R4 WiFi. Terminal web, memoria EEPROM, directorios, variables, editor y máquina virtual NX. No es Linux ni ejecuta código en el ordenador conectado por USB. Incluye una prueba de teclado USB con confirmación física.

## Instalación

Abre `NEXUS96/NEXUS96.ino` en Arduino IDE, selecciona Arduino UNO R4 WiFi, verifica y sube. Conserva una copia de tus archivos importantes antes de actualizar. Usa el modo AP por defecto. Conéctate a NEXUS-96 y abre `http://192.168.4.1`; claves de laboratorio en `NEXUS96/Config.h`. Cambia ambas por claves propias antes de guardar una contraseña de router. Consulta [LEEME.txt](LEEME.txt).

## Repositorio de aplicaciones

Publica esta estructura en un repositorio público de GitHub con rama `main`. No publiques credenciales ni tus configuraciones privadas. La carpeta `packages/` contiene `index.txt` y programas `.nx` de ejemplo. Añade un nombre por línea (sin extensión) en `index.txt` y su correspondiente `nombre.nx` (máximo 432 bytes de texto; nombres ASCII en minúsculas, dígitos, guion y guion bajo, hasta 24 caracteres). El índice tiene el mismo límite de 432 bytes. Los programas se ejecutan solamente en la VM local y no se ejecutan automáticamente al instalar.

En la terminal web:

```text
net set NOMBRE DE TU WIFI
```

Introduce la contraseña del router en el campo oculto. Se guarda en EEPROM sin cifrado. Después:

```text
repo set TU_USUARIO/NEXUS-96
net test
```

Reconecta al AP del Arduino cuando reaparezca, entra en la terminal y escribe `net result`. Para descargar e instalar:

```text
nxpkg update
```

Reconecta y consulta `net result`, `nxpkg search`. Después:

```text
nxpkg install triple
```

Reconecta y consulta `net result`, luego `run /usr/apps/triple.nx` (resultado 21). También puede actualizar el índice automáticamente si el paquete no aparece en la caché. Los paquetes integrados se instalan localmente sin cambiar de red.

No se reinicia el microcontrolador para las descargas; se cierra el servidor, se cambia a modo STA temporalmente y se intenta recuperar el AP, incluso si falla la operación. El resultado se conserva en RAM hasta el siguiente trabajo o reinicio. Si pierdes alimentación, el trabajo se cancela y el siguiente arranque normal vuelve al AP. Se conservan las correcciones de v0.7.1 que el usuario verificó en la placa: timeout TLS de 15 s, omisión de WiFi.end() al pasar de AP a STA, 2 s de espera tras disconnect y 3 s tras conexión. La integración con HID todavía no está verificada en hardware real.

## Precauciones

Servidor HTTP local sin TLS; red de confianza, no exponer a Internet. Las contraseñas de demostración no son adecuadas para uso habitual. La contraseña del router no se muestra en el historial pero se conserva sin cifrar; `net forget` la elimina del registro de configuración. No incluyas credenciales personales en el repositorio. Usa un repositorio de confianza; sin firmas ni dependencias. El código de la VM no tiene acceso a USB HID, archivos ni red. Se conserva el formato de memoria de v0.6; `repo set` ocupa un registro de archivos. No se garantiza persistencia si se corta la alimentación durante una escritura.

## HID Lab

Consulta [HID_LAB.md](HID_LAB.md) para crear los archivos de prueba, ordenar y previsualizar las secuencias y enviar texto fijo a un editor abierto voluntariamente con hid arm y hid run, sin pulsador. No hay ejecución al conectar USB, órdenes del sistema operativo anfitrión, teclas especiales, lectura de datos del PC ni acceso de los paquetes NX a HID.
