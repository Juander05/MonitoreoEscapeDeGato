
/*
  MODOS:
  0 = Automatico local
  1 = Automatico nube
  2 = Manual

  SENSORES:
  KY-018: GPIO 36
  KY-037: GPIO 39
  PIR:    GPIO 34
  FC-51:  GPIO 35

  ACTUADORES:
  Motor L298N: IN1 14, IN2 13, ENA 27
  Bomba L298N: IN3 25, IN4 26
  Buzzer: GPIO 32
  Rele: GPIO 33
*/

// 1. ADAFRUIT IO - CREDENCIALES

#include "AdafruitIO_WiFi.h"

#define IO_USERNAME ""
#define IO_KEY      ""

#define WIFI_SSID   ""
#define WIFI_PASS   ""

AdafruitIO_WiFi io(
  IO_USERNAME,
  IO_KEY,
  WIFI_SSID,
  WIFI_PASS
);

// 2. FEEDS ADAFRUIT IO

// Modo de operacion
AdafruitIO_Feed *feedModo =
  io.feed("modo-operacion");

// Sensores
AdafruitIO_Feed *feedLuz =
  io.feed("sensor-luz");

AdafruitIO_Feed *feedSonido =
  io.feed("sensor-sonido");

AdafruitIO_Feed *feedPIR =
  io.feed("sensor-pir");

AdafruitIO_Feed *feedPresencia =
  io.feed("sensor-presencia");

// Controles de actuadores
AdafruitIO_Feed *feedMotor =
  io.feed("control-motor");

AdafruitIO_Feed *feedBomba =
  io.feed("control-bomba");

AdafruitIO_Feed *feedBuzzer =
  io.feed("control-buzzer");

AdafruitIO_Feed *feedRele =
  io.feed("control-rele");

// Estado general
AdafruitIO_Feed *feedEstado =
  io.feed("estado-actuadores");

// 3. PINES

// Sensores
const int SENSOR_LUZ = 36;
const int SENSOR_SONIDO = 39;
const int SENSOR_PIR = 34;
const int SENSOR_IR = 35;

// Motor
const int MOTOR_IN1 = 14;
const int MOTOR_IN2 = 13;
const int MOTOR_ENA = 27;

// Bomba
const int BOMBA_IN3 = 25;
const int BOMBA_IN4 = 26;

// Otros actuadores
const int BUZZER = 32;
const int RELE = 33;

// 4. CONFIGURACION

// Umbrales ADC
const int UMBRAL_SONIDO = 100;
const int UMBRAL_LUZ = 2000;

// FALSE: lectura menor significa mas luz
const bool VALOR_ALTO_ES_LUZ = false;

// Estados digitales
const int PIR_ACTIVO = HIGH;
const int IR_ACTIVO = LOW;

// Rele activo en HIGH (logica invertida)
const int RELE_ENCENDIDO = HIGH;
const int RELE_APAGADO = LOW;

// Motor
const int FRECUENCIA_PWM = 5000;
const int RESOLUCION_PWM = 8;

const int PWM_ARRANQUE = 230;
const int VELOCIDAD_MOTOR = 200;

const unsigned long DURACION_MOTOR = 1000;
const unsigned long TIEMPO_IMPULSO = 150;
const unsigned long ESPERA_MOTOR = 10000;

// Tiempos
const unsigned long ESTABILIZACION_PIR = 30000;
const unsigned long DURACION_BUZZER = 1000;
const unsigned long TIEMPO_PRESENCIA = 10000;

// Publicacion de datos
const unsigned long INTERVALO_ADC = 60000;
const unsigned long INTERVALO_ESTADO = 60000;

// Filtros y limites para publicaciones digitales
const unsigned long FILTRO_DIGITAL = 300;
const unsigned long INTERVALO_MIN_PUBLICACION_DIGITAL = 2000;
const unsigned long INTERVALO_MIN_ESTADO_CAMBIO = 5000;

// El evento sonoro en nube respeta el cooldown del motor.
const unsigned long INTERVALO_EVENTO_SONIDO = 10000;

// 5. MODOS DE OPERACION

enum ModoOperacion {
  AUTOMATICO_LOCAL = 0,
  AUTOMATICO_NUBE = 1,
  MANUAL = 2
};

// Modo solicitado por dashboard
int modoSolicitado = AUTOMATICO_LOCAL;

// Modo ejecutado realmente por ESP32
ModoOperacion modoEfectivo = AUTOMATICO_LOCAL;

// 6. VARIABLES DE SENSORES

int valorLuz = 0;
int valorSonido = 0;

bool hayLuz = false;
bool sonidoDetectado = false;
bool movimientoDetectado = false;
bool presenciaDetectada = false;

bool sonidoAnterior = false;
bool movimientoAnterior = false;

// Estados publicados
bool pirAnteriorPublicado = false;
bool presenciaAnteriorPublicada = false;

bool primerEstadoPIR = true;
bool primeraPresencia = true;

// Filtro de estabilidad para entradas digitales
bool pirLecturaAnterior = false;
bool pirEntradaInicializada = false;
unsigned long pirInicioCambio = 0;

bool irLecturaAnterior = false;
bool irEntradaInicializada = false;
unsigned long irInicioCambio = 0;

// Control de publicaciones de sensores digitales
unsigned long ultimaPublicacionPIR = 0;
unsigned long ultimaPublicacionPresencia = 0;

// Control de eventos sonoros enviados a la nube
bool sonidoAnteriorPublicado = false;
bool primerEventoSonido = true;
unsigned long ultimaPublicacionEventoSonido = 0;

// 7. VARIABLES DE ACTUADORES

bool motorActivo = false;
bool motorTemporizado = false;
bool motorOrdenNubeActiva = false;

bool bombaActiva = false;

bool buzzerManualActivo = false;
bool buzzerOrdenNubeActiva = false;

bool releActivo = false;

// 8. VARIABLES DE TIEMPO

unsigned long inicioSistema = 0;

unsigned long inicioMotor = 0;
unsigned long ultimoMovimientoMotor = 0;

unsigned long inicioPresencia = 0;

unsigned long buzzerHasta = 0;

unsigned long ultimaImpresion = 0;
unsigned long ultimaPublicacionADC = 0;
unsigned long ultimaPublicacionEstado = 0;
bool primerEstadoPublicado = true;

// 9. VARIABLES DE PRESENCIA

bool presenciaRegistrada = false;
bool alertaPresenciaEmitida = false;

// 10. VARIABLES DE CONEXION

bool conexionAnterior = false;

String ultimoEstadoPublicado = "";

// 11. FUNCIONES AUXILIARES

bool conectado() {
  return io.status() >= AIO_CONNECTED;
}

String nombreModo(ModoOperacion modo) {

  switch (modo) {

    case AUTOMATICO_LOCAL:
      return "AUTOMATICO LOCAL";

    case AUTOMATICO_NUBE:
      return "AUTOMATICO NUBE";

    case MANUAL:
      return "MANUAL";
  }

  return "DESCONOCIDO";
}

bool valorEsON(AdafruitIO_Data *data) {

  String valor = data->toString();

  valor.trim();
  valor.toUpperCase();

  return valor == "ON";
}

// 12. CONTROL DEL MOTOR

void detenerMotor() {

  ledcWrite(MOTOR_ENA, 0);

  digitalWrite(MOTOR_IN1, LOW);
  digitalWrite(MOTOR_IN2, LOW);

  motorActivo = false;
  motorTemporizado = false;
}

void iniciarMotorTemporizado() {

  unsigned long ahora = millis();

  if (motorActivo) {
    return;
  }

  if (ahora - ultimoMovimientoMotor < ESPERA_MOTOR) {
    return;
  }

  digitalWrite(MOTOR_IN1, HIGH);
  digitalWrite(MOTOR_IN2, LOW);

  ledcWrite(MOTOR_ENA, PWM_ARRANQUE);

  motorActivo = true;
  motorTemporizado = true;

  inicioMotor = ahora;
  ultimoMovimientoMotor = ahora;
}

void iniciarMotorManual() {

  detenerMotor();

  digitalWrite(MOTOR_IN1, HIGH);
  digitalWrite(MOTOR_IN2, LOW);

  ledcWrite(MOTOR_ENA, VELOCIDAD_MOTOR);

  motorActivo = true;
  motorTemporizado = false;
}

void actualizarMotorTemporizado() {

  if (!motorActivo || !motorTemporizado) {
    return;
  }

  unsigned long ahora = millis();
  unsigned long transcurrido = ahora - inicioMotor;

  // Reducir PWM despues del impulso inicial
  if (transcurrido >= TIEMPO_IMPULSO &&
      transcurrido < DURACION_MOTOR) {

    ledcWrite(MOTOR_ENA, VELOCIDAD_MOTOR);
  }

  // Detener despues de un segundo
  if (transcurrido >= DURACION_MOTOR) {

    detenerMotor();

    Serial.println("[ACCION] Motor detenido");

    if (motorOrdenNubeActiva && conectado()) {

      motorOrdenNubeActiva = false;

      feedMotor->save("OFF");
    }
  }
}

void actualizarMotorLocal() {

  bool nuevoSonido =
    sonidoDetectado && !sonidoAnterior;

  if (nuevoSonido) {

    if (!motorActivo &&
        millis() - ultimoMovimientoMotor >= ESPERA_MOTOR) {

      iniciarMotorTemporizado();

      if (motorActivo) {
        Serial.println("[LOCAL] Motor activado por sonido");
      }
    }
  }

  sonidoAnterior = sonidoDetectado;
}

// 13. CONTROL DE LA BOMBA

void apagarBomba() {

  digitalWrite(BOMBA_IN3, LOW);
  digitalWrite(BOMBA_IN4, LOW);

  bombaActiva = false;
}

void encenderBomba() {

  digitalWrite(BOMBA_IN3, HIGH);
  digitalWrite(BOMBA_IN4, LOW);

  bombaActiva = true;
}

// 14. CONTROL DEL BUZZER

void activarBuzzer(unsigned long duracion) {

  unsigned long nuevoLimite = millis() + duracion;

  if ((long)(nuevoLimite - buzzerHasta) > 0) {
    buzzerHasta = nuevoLimite;
  }
}

void actualizarBuzzer() {

  // En modo manual se conserva el estado
  // hasta recibir una orden OFF.
  if (buzzerManualActivo) {

    digitalWrite(BUZZER, HIGH);
    return;
  }

  if ((long)(buzzerHasta - millis()) > 0) {

    digitalWrite(BUZZER, HIGH);

  } else {

    digitalWrite(BUZZER, LOW);

    // Apagar el control de nube al terminar
    if (buzzerOrdenNubeActiva && conectado()) {

      buzzerOrdenNubeActiva = false;

      feedBuzzer->save("OFF");
    }
  }
}

// 15. LECTURA DE SENSORES

// Lee una entrada digital y solo acepta el nuevo estado
// cuando permanece estable durante FILTRO_DIGITAL.
void actualizarEntradaEstable(
  int pin,
  int nivelActivo,
  bool &estadoEstable,
  bool &lecturaAnterior,
  bool &entradaInicializada,
  unsigned long &inicioCambio
) {

  bool lecturaActual = digitalRead(pin) == nivelActivo;
  unsigned long ahora = millis();

  if (!entradaInicializada) {
    lecturaAnterior = lecturaActual;
    inicioCambio = ahora;
    entradaInicializada = true;
  }

  if (lecturaActual != lecturaAnterior) {
    lecturaAnterior = lecturaActual;
    inicioCambio = ahora;
  }

  if (ahora - inicioCambio >= FILTRO_DIGITAL) {
    estadoEstable = lecturaAnterior;
  }
}

void leerSensores() {

  valorLuz = analogRead(SENSOR_LUZ);
  valorSonido = analogRead(SENSOR_SONIDO);

  // Interpretacion invertida del KY-018
  hayLuz = VALOR_ALTO_ES_LUZ
           ? valorLuz >= UMBRAL_LUZ
           : valorLuz <= UMBRAL_LUZ;

  sonidoDetectado = valorSonido >= UMBRAL_SONIDO;

  // El PIR conserva su estabilizacion inicial de 30 segundos.
  if (millis() - inicioSistema >= ESTABILIZACION_PIR) {

    actualizarEntradaEstable(
      SENSOR_PIR,
      PIR_ACTIVO,
      movimientoDetectado,
      pirLecturaAnterior,
      pirEntradaInicializada,
      pirInicioCambio
    );

  } else {

    movimientoDetectado = false;
    pirEntradaInicializada = false;
  }

  // El FC-51 tambien utiliza filtro de estabilidad.
  actualizarEntradaEstable(
    SENSOR_IR,
    IR_ACTIVO,
    presenciaDetectada,
    irLecturaAnterior,
    irEntradaInicializada,
    irInicioCambio
  );
}

// 16. ZONA DE PELIGRO - LOCAL

void actualizarZonaPeligroLocal() {

  bool nuevoMovimiento =
    movimientoDetectado && !movimientoAnterior;

  // Movimiento en oscuridad: foco
  if (movimientoDetectado && !hayLuz) {

    digitalWrite(RELE, RELE_ENCENDIDO);

    releActivo = true;

  } else {

    digitalWrite(RELE, RELE_APAGADO);

    releActivo = false;
  }

  // Movimiento con luz: buzzer
  if (nuevoMovimiento && hayLuz) {

    activarBuzzer(DURACION_BUZZER);

    Serial.println("[LOCAL] Movimiento con luz: buzzer");
  }

  if (nuevoMovimiento && !hayLuz) {

    Serial.println("[LOCAL] Movimiento en oscuridad: rele");
  }

  movimientoAnterior = movimientoDetectado;
}

// 17. ZONA DE ESPERA - LOCAL

void actualizarPresenciaLocal() {

  if (presenciaDetectada) {

    if (!presenciaRegistrada) {

      inicioPresencia = millis();

      presenciaRegistrada = true;
      alertaPresenciaEmitida = false;

      Serial.println("[LOCAL] Presencia detectada");
    }

    if (!alertaPresenciaEmitida &&
        millis() - inicioPresencia >= TIEMPO_PRESENCIA) {

      alertaPresenciaEmitida = true;

      Serial.println("[LOCAL] Presencia persistente");

      // Buzzer solamente con luz
      if (hayLuz) {

        activarBuzzer(2000);

      } else {

        Serial.println("[LOCAL] Buzzer omitido por oscuridad");
      }
    }

  } else {

    presenciaRegistrada = false;
    alertaPresenciaEmitida = false;
  }
}

// 18. APAGAR TODOS LOS ACTUADORES

void apagarActuadores() {

  detenerMotor();

  apagarBomba();

  buzzerManualActivo = false;
  buzzerHasta = 0;
  buzzerOrdenNubeActiva = false;

  digitalWrite(BUZZER, LOW);

  digitalWrite(RELE, RELE_APAGADO);

  releActivo = false;

  motorOrdenNubeActiva = false;
}

// 19. SINCRONIZAR CONTROLES MANUALES

void sincronizarControlesManuales() {

  if (!conectado() || modoEfectivo != MANUAL) {
    return;
  }

  Serial.println("[NUBE] Sincronizando controles manuales");

  feedMotor->get();
  feedBomba->get();
  feedBuzzer->get();
  feedRele->get();
}

// 20. APLICAR MODO SOLICITADO

void aplicarModoSolicitado() {

  ModoOperacion nuevoModo;

  // Automatico nube requiere conexion
  if (modoSolicitado == AUTOMATICO_NUBE) {

    if (conectado()) {

      nuevoModo = AUTOMATICO_NUBE;

    } else {

      nuevoModo = AUTOMATICO_LOCAL;
    }

  } else if (modoSolicitado == MANUAL) {

    nuevoModo = MANUAL;

  } else {

    nuevoModo = AUTOMATICO_LOCAL;
  }

  if (nuevoModo == modoEfectivo) {

    // Si sigue en manual, se puede
    // volver a sincronizar con el dashboard.
    if (nuevoModo == MANUAL && conectado()) {
      sincronizarControlesManuales();
    }

    return;
  }

  // Apagar antes de transferir el control
  apagarActuadores();

  modoEfectivo = nuevoModo;

  // Al entrar a nube, permitir reportar un sonido que ya este
  // presente como evento inicial del modo nube.
  if (modoEfectivo == AUTOMATICO_NUBE) {
    sonidoAnteriorPublicado = false;
  }

  // Evitar falsas detecciones al cambiar
  sonidoAnterior = sonidoDetectado;
  movimientoAnterior = movimientoDetectado;

  presenciaRegistrada = false;
  alertaPresenciaEmitida = false;

  if (modoEfectivo == AUTOMATICO_LOCAL) {

    ultimoMovimientoMotor = millis() - ESPERA_MOTOR;

    Serial.println("[MODO] AUTOMATICO LOCAL ACTIVADO");

  } else if (modoEfectivo == AUTOMATICO_NUBE) {

    Serial.println("[MODO] AUTOMATICO NUBE ACTIVADO");

  } else {

    Serial.println("[MODO] MANUAL ACTIVADO");

    sincronizarControlesManuales();
  }
}

// 21. CALLBACK: MODO

void recibirModo(AdafruitIO_Data *data) {

  int nuevoModo = data->toInt();

  if (nuevoModo < 0 || nuevoModo > 2) {

    Serial.println("[ERROR] Modo recibido no valido");

    return;
  }

  modoSolicitado = nuevoModo;

  Serial.print("[NUBE] Modo solicitado: ");
  Serial.println(modoSolicitado);

  aplicarModoSolicitado();
}

// 22. CALLBACK: MOTOR

void recibirMotor(AdafruitIO_Data *data) {

  bool encender = valorEsON(data);

  // Automatico nube
  if (modoEfectivo == AUTOMATICO_NUBE) {

    if (encender) {

      if (!motorActivo) {

        iniciarMotorTemporizado();

        if (motorActivo) {

          motorOrdenNubeActiva = true;

          Serial.println("[NUBE] Motor activado");
        } else {

          // Rechazar la orden si el motor
          // esta dentro del periodo de espera.
          if (conectado()) {
            feedMotor->save("OFF");
          }
        }
      }
    }

    return;
  }

  // Manual
  if (modoEfectivo == MANUAL) {

    if (encender) {

      iniciarMotorManual();

    } else {

      detenerMotor();
    }

    Serial.println("[MANUAL] Orden de motor recibida");
  }
}

// 23. CALLBACK: BOMBA

void recibirBomba(AdafruitIO_Data *data) {

  // La bomba solo funciona en modo manual
  if (modoEfectivo != MANUAL) {
    return;
  }

  if (valorEsON(data)) {

    encenderBomba();

  } else {

    apagarBomba();
  }

  Serial.println("[MANUAL] Orden de bomba recibida");
}

// 24. CALLBACK: BUZZER

void recibirBuzzer(AdafruitIO_Data *data) {

  bool encender = valorEsON(data);

  // Automatico nube
  if (modoEfectivo == AUTOMATICO_NUBE) {

    if (encender) {

      if (!buzzerOrdenNubeActiva) {

        buzzerManualActivo = false;

        activarBuzzer(DURACION_BUZZER);

        buzzerOrdenNubeActiva = true;

        Serial.println("[NUBE] Buzzer activado");
      }
    }

    return;
  }

  // Manual
  if (modoEfectivo == MANUAL) {

    buzzerHasta = 0;

    buzzerManualActivo = encender;

    digitalWrite(BUZZER, encender ? HIGH : LOW);

    Serial.println("[MANUAL] Orden de buzzer recibida");
  }
}

// 25. CALLBACK: RELE

void recibirRele(AdafruitIO_Data *data) {

  bool encender = valorEsON(data);

  if (modoEfectivo == AUTOMATICO_NUBE ||
      modoEfectivo == MANUAL) {

    digitalWrite(
      RELE,
      encender ? RELE_ENCENDIDO : RELE_APAGADO
    );

    releActivo = encender;

    Serial.println("[NUBE/MANUAL] Orden de rele recibida");
  }
}

// 26. PUBLICAR SENSORES

void publicarSensores() {

  if (!conectado()) {
    return;
  }

  unsigned long ahora = millis();

  // Detectar un nuevo evento sonoro sin depender
  // del intervalo de publicacion del ADC.
  bool nuevoEventoSonido =
    sonidoDetectado && !sonidoAnteriorPublicado;

  sonidoAnteriorPublicado = sonidoDetectado;

  bool sonidoPublicadoPorEvento = false;

  // En automatico nube, enviar el valor alto cuando
  // aparece un nuevo evento.
  if (modoEfectivo == AUTOMATICO_NUBE &&
      nuevoEventoSonido &&
      (primerEventoSonido ||
       ahora - ultimaPublicacionEventoSonido >= INTERVALO_EVENTO_SONIDO)) {

    feedSonido->save(valorSonido);

    ultimaPublicacionEventoSonido = ahora;
    primerEventoSonido = false;
    sonidoPublicadoPorEvento = true;
  }

  // Lecturas analogicas cada 60 segundos.
  // Si el sonido ya se publico como evento en este ciclo,
  // no duplicar esa publicacion.
  if (ahora - ultimaPublicacionADC >= INTERVALO_ADC) {

    ultimaPublicacionADC = ahora;

    feedLuz->save(valorLuz);

    // En nube, no volver a publicar un nivel alto por el simple
    // intervalo: la Action debe reaccionar al evento, no a un
    // sonido que permanece por encima del umbral.
    if (!sonidoPublicadoPorEvento &&
        (modoEfectivo != AUTOMATICO_NUBE || !sonidoDetectado)) {
      feedSonido->save(valorSonido);
    }
  }

  // PIR: publicar solo estados confirmados
  if ((primerEstadoPIR ||
       movimientoDetectado != pirAnteriorPublicado) &&
      (primerEstadoPIR ||
       ahora - ultimaPublicacionPIR >= INTERVALO_MIN_PUBLICACION_DIGITAL)) {

    feedPIR->save(movimientoDetectado ? 1 : 0);

    pirAnteriorPublicado = movimientoDetectado;
    ultimaPublicacionPIR = ahora;
    primerEstadoPIR = false;
  }

  // FC-51: misma proteccion contra fluctuaciones.
  if ((primeraPresencia ||
       presenciaDetectada != presenciaAnteriorPublicada) &&
      (primeraPresencia ||
       ahora - ultimaPublicacionPresencia >= INTERVALO_MIN_PUBLICACION_DIGITAL)) {

    feedPresencia->save(presenciaDetectada ? 1 : 0);

    presenciaAnteriorPublicada = presenciaDetectada;
    ultimaPublicacionPresencia = ahora;
    primeraPresencia = false;
  }
}

// 27. PUBLICAR ESTADO DE ACTUADORES

void publicarEstado() {

  if (!conectado()) {
    return;
  }

  String estado = "";

  estado += "Modo:";
  estado += nombreModo(modoEfectivo);

  estado += ";Motor:";
  estado += motorActivo ? "ON" : "OFF";

  estado += ";Bomba:";
  estado += bombaActiva ? "ON" : "OFF";

  estado += ";Buzzer:";
  estado += digitalRead(BUZZER) ? "ON" : "OFF";

  estado += ";Rele:";
  estado += releActivo ? "ON" : "OFF";

  unsigned long ahora = millis();

  bool cambioEstado = estado != ultimoEstadoPublicado;
  bool tiempoPeriodic =
    ahora - ultimaPublicacionEstado >= INTERVALO_ESTADO;

  bool puedePublicarCambio =
    cambioEstado &&
    (primerEstadoPublicado ||
     ahora - ultimaPublicacionEstado >= INTERVALO_MIN_ESTADO_CAMBIO);

  // Publicar al inicio, ante cambios (con limite de 5 s)
  // o como maximo cada 60 segundos.
  if (primerEstadoPublicado || puedePublicarCambio || tiempoPeriodic) {

    feedEstado->save(estado);

    ultimoEstadoPublicado = estado;
    ultimaPublicacionEstado = ahora;
    primerEstadoPublicado = false;
  }
}

// 28. MONITOR SERIAL

void mostrarEstado() {

  Serial.println("\n====================");

  Serial.print("Conexion: ");
  Serial.println(conectado() ? "CONECTADO" : "DESCONECTADO");

  Serial.print("Modo solicitado: ");
  Serial.println(modoSolicitado);

  Serial.print("Modo efectivo: ");
  Serial.println(nombreModo(modoEfectivo));

  Serial.println("------------------------------");

  Serial.print("Luz ADC: ");
  Serial.print(valorLuz);
  Serial.print(" | ");
  Serial.println(hayLuz ? "ILUMINADO" : "OSCURO");

  Serial.print("Sonido ADC: ");
  Serial.print(valorSonido);
  Serial.print(" | ");
  Serial.println(sonidoDetectado ? "DETECTADO" : "NORMAL");

  Serial.print("PIR: ");
  Serial.println(movimientoDetectado ? "MOVIMIENTO" : "SIN MOVIMIENTO");

  Serial.print("FC-51: ");
  Serial.println(presenciaDetectada ? "OCUPADO" : "LIBRE");

  Serial.println("------------------------------");

  Serial.print("Motor: ");
  Serial.println(motorActivo ? "ON" : "OFF");

  Serial.print("Bomba: ");
  Serial.println(bombaActiva ? "ON" : "OFF");

  Serial.print("Buzzer: ");
  Serial.println(digitalRead(BUZZER) ? "ON" : "OFF");

  Serial.print("Rele: ");
  Serial.println(releActivo ? "ON" : "OFF");

  Serial.println("==============================");
}

// 29. CONFIGURACION INICIAL

void setup() {

  Serial.begin(9600);

  analogReadResolution(12);

  // Sensores
  pinMode(SENSOR_LUZ, INPUT);
  pinMode(SENSOR_SONIDO, INPUT);
  pinMode(SENSOR_PIR, INPUT);
  pinMode(SENSOR_IR, INPUT);

  // Motor
  pinMode(MOTOR_IN1, OUTPUT);
  pinMode(MOTOR_IN2, OUTPUT);

  ledcAttach(
    MOTOR_ENA,
    FRECUENCIA_PWM,
    RESOLUCION_PWM
  );

  // Bomba
  pinMode(BOMBA_IN3, OUTPUT);
  pinMode(BOMBA_IN4, OUTPUT);

  // Buzzer y rele
  pinMode(BUZZER, OUTPUT);
  pinMode(RELE, OUTPUT);

  // Estados iniciales seguros
  apagarActuadores();

  inicioSistema = millis();

  // Permitir la primera activacion del motor
  ultimoMovimientoMotor = millis() - ESPERA_MOTOR;

  // REGISTRAR CALLBACKS

  feedModo->onMessage(recibirModo);

  feedMotor->onMessage(recibirMotor);
  feedBomba->onMessage(recibirBomba);
  feedBuzzer->onMessage(recibirBuzzer);
  feedRele->onMessage(recibirRele);

  // CONECTAR ADAFRUIT IO

  Serial.println("\n==============================");
  Serial.println("");
  Serial.println("");
  Serial.println("==============================");

  Serial.println("[INFO] Iniciando conexion...");

  io.connect();

  Serial.println("[INFO] Esperando conexion con Adafruit IO");
}

// 30. CICLO PRINCIPAL

void loop() {

  // Mantener comunicacion con Adafruit IO
  io.run();

  bool conectadoAhora = conectado();

  // DETECTAR CONEXION Y DESCONEXION

  if (conectadoAhora != conexionAnterior) {

    conexionAnterior = conectadoAhora;

    if (conectadoAhora) {

      Serial.println("[RED] Conexion con Adafruit IO restablecida");

      // Recuperar el modo solicitado
      feedModo->get();

      // Preparar publicaciones tras reconectar.
      // Los estados digitales se vuelven a sincronizar una vez.
      ultimaPublicacionADC = 0;
      ultimaPublicacionEstado = 0;
      ultimoEstadoPublicado = "";
      primerEstadoPublicado = true;
      primerEstadoPIR = true;
      primeraPresencia = true;

    } else {

      Serial.println("[RED] Conexion perdida");

      // Si estaba en nube, apagar actuadores
      // y activar automatico local.
      if (modoEfectivo == AUTOMATICO_NUBE) {

        apagarActuadores();

        modoEfectivo = AUTOMATICO_LOCAL;

        ultimoMovimientoMotor = millis() - ESPERA_MOTOR;

        sonidoAnterior = sonidoDetectado;
        movimientoAnterior = movimientoDetectado;

        presenciaRegistrada = false;
        alertaPresenciaEmitida = false;

        Serial.println("[RESPALDO] AUTOMATICO LOCAL ACTIVADO");
      }

      // Si estaba en manual, apagar las salidas
      // y conservar el modo manual sin conexion.
      else if (modoEfectivo == MANUAL) {

        apagarActuadores();

        Serial.println("[SEGURIDAD] Actuadores apagados");
        Serial.println("[INFO] Modo manual sin conexion");
      }

      // Si estaba en automatico local,
      // continua funcionando normalmente.
    }
  }

  // LEER SENSORES

  leerSensores();

  // CONTROL SEGUN MODO EFECTIVO

  if (modoEfectivo == AUTOMATICO_LOCAL) {

    actualizarMotorLocal();

    actualizarZonaPeligroLocal();

    actualizarPresenciaLocal();
  }

  // Los temporizadores funcionan tambien
  // en automatico nube.
  actualizarMotorTemporizado();

  actualizarBuzzer();

  // COMUNICACION CON ADAFRUIT IO

  if (conectado()) {

    publicarSensores();

    publicarEstado();
  }

  // MONITOR SERIAL

  if (millis() - ultimaImpresion >= 1000) {

    ultimaImpresion = millis();

    mostrarEstado();
  }
}
