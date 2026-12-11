// ======================================================
// CÓDIGO ADAPTADO PARA ESP32 (ESP-WROOM-32)
// Monitor Serial: 250000 Baud
// ======================================================

// Pinos analógicos (Utilizando canais do ADC1)
const int xPin = 36; // VP (ADC1_CH0)
const int yPin = 39; // VN (ADC1_CH3)
const int zPin = 34; // GPIO34 (ADC1_CH6)

// Variáveis de calibração
float zeroX = 0;
float zeroY = 0;
float zeroZ = 0;

// Configurações para ESP32 (3.3V e ADC de 12 bits -> 4095)
const float VCC = 3.3;          // Tensão de referência
const float SENSITIVITY = 0.33; // 330 mV/g
const float ADC_RESOLUTION = 4095.0; 

// Armazenamento de amostras (3200 amostras a 1600 Hz = 2 segundos)
const int numSamples = 3200;   
float xSamples[numSamples] = {0};
float ySamples[numSamples] = {0};
float zSamples[numSamples] = {0};
int sampleIndex = 0;
bool bufferCheio = false;

// Controle de tempo e estado
unsigned long lastSampleTime = 0;
const unsigned long sampleInterval = 625; // 625 microsegundos (1600 Hz)
bool coletaAtiva = true;

// Protótipos de funções
void calibrate();
void showOctaveFormat();
float readAxis(int pin, float zeroValue);

void setup() {
  Serial.begin(250000);
  
  // No ESP32, pinos ADC34, 36 e 39 são estritamente entradas analógicas
  pinMode(xPin, INPUT);
  pinMode(yPin, INPUT);
  pinMode(zPin, INPUT);
  
  // Configura resolução do ADC para 12 bits (0 a 4095) e atenuação de 11dB (0 a ~3.3V)
  analogReadResolution(12);
  analogSetPinAttenuation(xPin, ADC_11db);
  analogSetPinAttenuation(yPin, ADC_11db);
  analogSetPinAttenuation(zPin, ADC_11db);
  
  Serial.println("Sistema ESP32 iniciado. Comandos disponíveis:");
  Serial.println("'calibrar' - Calibrar sensor");
  Serial.println("'amostras' - Exibir amostras para Octave");
  Serial.println("'pausar'   - Pausar coleta de dados");
  Serial.println("'retomar'  - Retomar coleta de dados");
  Serial.println("X,Y,Z");
  delay(1000);
}

void loop() {
  // Verificar comandos serial
  if (Serial.available()) {
    String command = Serial.readStringUntil('\n');
    command.trim();
    
    if (command.equalsIgnoreCase("calibrar")) {
      calibrate();
      Serial.println("Calibracao completa!");
    }
    else if (command.equalsIgnoreCase("amostras")) {
      coletaAtiva = false;
      showOctaveFormat();
    }
    else if (command.equalsIgnoreCase("pausar")) {
      coletaAtiva = false;
      Serial.println("Coleta PAUSADA");
    }
    else if (command.equalsIgnoreCase("retomar")) {
      coletaAtiva = true;
      lastSampleTime = micros();
      Serial.println("Coleta RETOMADA");
    }
  }

  // Coletar amostras no intervalo de 625us
  if (coletaAtiva && (micros() - lastSampleTime >= sampleInterval)) {
    lastSampleTime = micros();
    
    // Ler e converter para g (ou m/s²)
    float x = readAxis(xPin, zeroX);
    float y = readAxis(yPin, zeroY);
    float z = readAxis(zPin, zeroZ);
    
    // Armazenar amostras
    xSamples[sampleIndex] = x;
    ySamples[sampleIndex] = y;
    zSamples[sampleIndex] = z;
    
    // Exibir dados no formato para Serial Plotter
    Serial.print(x);
    Serial.print(",");
    Serial.print(y);
    Serial.print(",");
    Serial.println(z);
    
    // Atualizar índice circular
    sampleIndex = (sampleIndex + 1) % numSamples;
    
    if (sampleIndex == 0) {
      bufferCheio = true;
    }
  }
  
  // Evita o bloqueio do Task Watchdog Timer no ESP32
  yield();
}

// Ler e converter eixo levando em conta os 12 bits do ESP32
float readAxis(int pin, float zeroValue) {
  int raw = analogRead(pin);
  
  // Converter leitura bruta (0-4095) para Tensão (0-3.3V)
  float voltage = (raw * VCC) / ADC_RESOLUTION;
  
  // Converter para g
  float gValue = (voltage - (zeroValue * VCC / ADC_RESOLUTION)) / SENSITIVITY;
  
  // Correção adicional para o eixo Z (se necessário)
  if (pin == zPin) {
    gValue *= 1.05;
  }
  
  return gValue;
}

void calibrate() {
  bool estadoAnterior = coletaAtiva;
  coletaAtiva = false;
  
  Serial.println("Calibrando... mantenha o sensor imovel!");
  
  int calSamples = 500;
  float sumX = 0, sumY = 0, sumZ = 0;
  
  for (int i = 0; i < calSamples; i++) {
    sumX += analogRead(xPin);
    sumY += analogRead(yPin);
    sumZ += analogRead(zPin);
    delay(5);
    yield();
  }
  
  zeroX = sumX / calSamples;
  zeroY = sumY / calSamples;
  zeroZ = sumZ / calSamples;
  
  for (int i = 0; i < numSamples; i++) {
    xSamples[i] = 0;
    ySamples[i] = 0;
    zSamples[i] = 0;
  }
  sampleIndex = 0;
  bufferCheio = false;
  
  Serial.print("Offsets calculados - X: ");
  Serial.print(zeroX);
  Serial.print(" Y: ");
  Serial.print(zeroY);
  Serial.print(" Z: ");
  Serial.println(zeroZ);
  
  coletaAtiva = estadoAnterior;
  lastSampleTime = micros();
}

void showOctaveFormat() {
  Serial.println("% USE A OPÇÃO CLEAR OUTPUT ANTES DE OBTER AS AMOSTRAS");
  delay(5000);
  
  Serial.println("% Copie TODO o bloco abaixo para o Octave Online");
  Serial.println("% Início do bloco de dados --------------------");
  Serial.println("dados = [");
  
  int amostrasExibidas = bufferCheio ? numSamples : sampleIndex;
  
  for (int i = 0; i < amostrasExibidas; i++) {
    int idx = bufferCheio ? (sampleIndex + i) % numSamples : i;
    
    // CORREÇÃO: Tempo em segundos baseado no intervalo correto de 625us (0.000625s)
    float tempo = i * (sampleInterval / 1000000.0);
    
    Serial.print("  ");
    Serial.print(tempo, 6); // 6 casas decimais
    Serial.print(", ");
    Serial.print(xSamples[idx], 4);
    Serial.print(", ");
    Serial.print(ySamples[idx], 4);
    Serial.print(", ");
    Serial.print(zSamples[idx], 4);
    
    if (i < amostrasExibidas - 1) {
      Serial.println(";");
    } else {
      Serial.println();
    }
    
    if (i % 100 == 0) yield(); // Previne acionamento do cão de guarda
  }
  
  Serial.println("];");
  
  Serial.println("% Comandos para plotagem:");
  Serial.println("figure; hold on;");
  Serial.println("plot(dados(:,1), dados(:,2), 'r', 'LineWidth', 1.5);");
  Serial.println("plot(dados(:,1), dados(:,3), 'g', 'LineWidth', 1.5);");
  Serial.println("plot(dados(:,1), dados(:,4), 'b', 'LineWidth', 1.5);");
  Serial.println("xlabel('Tempo (s)'); ylabel('Aceleração (g)');");
  Serial.println("title('Aceleração vs Tempo'); legend('Eixo X', 'Eixo Y', 'Eixo Z'); grid on; box on;");
  Serial.println("% Fim do bloco de dados ----------------------");
  Serial.println("Coleta pausada. Use 'retomar' para continuar.");
}