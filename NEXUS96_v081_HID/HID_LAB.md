# NEXUS-96 v0.8.1 — HID Lab

## Instalación y precauciones

Conserva una copia de tu v0.7.1 que funciona y de los datos importantes. Esta versión parte del ZIP v0.7 e incluye los cambios de red confirmados (timeout de 15 s, sin WiFi.end() al iniciar STA, 2 s tras disconnect y 3 s tras conectar). No incluye tus cambios privados de Config.h. Conserva el formato de EEPROM; no se puede garantizar la persistencia tras una actualización. Usa claves propias si tienes guardadas credenciales del router. No publiques tus contraseñas.

1. No conectes ningún pulsador ni cable adicional. Mantén el Arduino conectado por USB al PC de pruebas.
2. Abre NEXUS96/NEXUS96.ino con la placa Arduino UNO R4 WiFi seleccionada. Verifica y carga. Si falta Keyboard.h, usa la biblioteca Keyboard oficial de Arduino compatible con R4. Al incluir HID, Windows puede reasignar el puerto COM. Si falla una carga posterior, consulta https://docs.arduino.cc/tutorials/uno-r4-wifi/usb-hid/ y selecciona el puerto correcto; mantén el firmware ESP32 oficial. Guarda la versión estable para volver atrás.
3. Conéctate a la terminal desde el móvil. En tu propio PC de pruebas, abre un Bloc de notas vacío y coloca ahí el cursor tú mismo. No dejes otras aplicaciones con el foco ni mantengas modificadores del teclado pulsados. Se usan solo letras ASCII minúsculas, dígitos y espacio; otras distribuciones de teclado o Caps Lock pueden cambiar el resultado.

## Crear y ordenar recetas

`hid init` crea únicamente las rutas que faltan, sin sustituir archivos existentes. Consume 4 registros de la EEPROM si todos son nuevos (un directorio y tres archivos). Si no hay suficiente espacio, no escribe nada; consulta `df`. Si se interrumpe una escritura, puede haber un conjunto incompleto.

```text
hid init
hid list
cat /hid/order.txt
hid preview
```

La disposición por defecto es:

```text
/hid/
  hello.hid
  digits.hid
  order.txt
```

Cada receta contiene una o varias instrucciones fijas de prueba, una por línea: `HELLO`, `DIGITS`, `ALPHABET`, `SPACE`, `PAUSE` (300 ms). No hay texto arbitrario, teclas especiales ni intérprete de comandos del PC. Se admiten hasta seis entradas del orden y dieciséis instrucciones en conjunto. Las recetas y el orden no se ejecutan al guardarlos ni al conectar el USB.

Para cambiar el orden, escribe `nano /hid/order.txt`, luego `.clear` y una receta por línea, por ejemplo `digits.hid` y `hello.hid`. `.save`, `.exit`, `hid preview`. Para cambiar una receta, edita su archivo usando las instrucciones anteriores. No uses `.run` del editor ni `run` para recetas HID (son del intérprete NX, no de HID).

## Prueba sin pulsador

Con el Bloc de notas abierto y el cursor en el documento, escribe `hid arm` en la terminal del móvil. El firmware valida y copia la secuencia completa a RAM, muestra la previsualización y queda armado 30 segundos. No envía caracteres todavía. Escribe `hid run` para iniciar una cuenta atrás de tres segundos. No se repite automáticamente y se limita a 20 segundos de escritura. Consulta `hid status`. `DONE` indica que se enviaron los informes, no que el ordenador confirme haber recibido o mostrado el texto. La secuencia inicial debería escribir `nexus keyboard test 0123456789`.

La terminal sigue disponible durante la cuenta atrás y la prueba. `hid cancel` cancela al procesarse la solicitud; la latencia de la red puede retrasarla. Desconectar USB detiene la prueba. Una operación de red cancela cualquier prueba pendiente o activa; no se permite iniciar una desde modo STA. Apagar o reiniciar nunca reactiva un armado. Los paquetes NX siguen ejecutándose solamente en su máquina virtual local. Las únicas salidas posibles son patrones fijos de texto de prueba, sin Enter, teclas especiales, modificadores o texto arbitrario.

## Pruebas

Ejecutadas en C++ de escritorio con stubs (no hardware): 775 comprobaciones anteriores, pruebas de red y pruebas HID de orden, validación, previsualización sin salida USB, confirmación por terminal, cuenta atrás, expiración, cancelación, instantánea en RAM, errores de escritura y conservación de ficheros. No se ha compilado con el núcleo Renesas real ni verificado simultáneamente HID y WiFi en la placa. La primera comprobación física debe ser el ejemplo del Bloc de notas; no utilizar en otros equipos sin permiso.
