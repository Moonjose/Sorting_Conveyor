const int S0        = 4;
const int S1        = 5;
const int S2        = 10;
const int S3        = 11;
const int COLOR_OUT = 2;

const int READ_SAMPLES  = 5;
const int CALIB_SAMPLES = 20;

long fR_red = 0,   fG_red = 0,   fB_red = 0;
long fR_green = 0, fG_green = 0, fB_green = 0;
long fR_blue = 0,  fG_blue = 0,  fB_blue = 0;
bool gotR = false, gotG = false, gotB = false;

long readColorFreq(int s2val, int s3val) {
  digitalWrite(S2, s2val);
  digitalWrite(S3, s3val);
  delay(20);
  long sum = 0;
  for (int i = 0; i < READ_SAMPLES; i++) {
    sum += pulseIn(COLOR_OUT, LOW, 10000UL);
    delay(5);
  }
  return sum / READ_SAMPLES;
}

void readColor(long &r, long &g, long &b) {
  r = readColorFreq(LOW,  LOW);
  g = readColorFreq(HIGH, HIGH);
  b = readColorFreq(LOW,  HIGH);
}

void capture(const char* name, long &outR, long &outG, long &outB) {
  Serial.print("\n=== Calibrando ");
  Serial.print(name);
  Serial.println(" ===");
  Serial.println("Posicione o objeto. Coletando...");
  delay(1000);

  long sumR = 0, sumG = 0, sumB = 0;
  for (int i = 0; i < CALIB_SAMPLES; i++) {
    long r, g, b;
    readColor(r, g, b);
    sumR += r; sumG += g; sumB += b;
    Serial.print(".");
    delay(50);
  }
  outR = sumR / CALIB_SAMPLES;
  outG = sumG / CALIB_SAMPLES;
  outB = sumB / CALIB_SAMPLES;

  Serial.println();
  Serial.print(name);
  Serial.print(" -> R="); Serial.print(outR);
  Serial.print(" G="); Serial.print(outG);
  Serial.print(" B="); Serial.println(outB);
}

void printResults() {
  if (!gotR || !gotG || !gotB) {
    Serial.println("\nFalta calibrar:");
    if (!gotR) Serial.println(" - VERMELHO (envie 'r')");
    if (!gotG) Serial.println(" - VERDE (envie 'g')");
    if (!gotB) Serial.println(" - AZUL (envie 'b')");
    return;
  }

  Serial.println("\n=========================================");
  Serial.println("VALORES MEDIDOS:");
  Serial.print("VERMELHO: R="); Serial.print(fR_red);
  Serial.print(" G="); Serial.print(fG_red);
  Serial.print(" B="); Serial.println(fB_red);
  Serial.print("VERDE:    R="); Serial.print(fR_green);
  Serial.print(" G="); Serial.print(fG_green);
  Serial.print(" B="); Serial.println(fB_green);
  Serial.print("AZUL:     R="); Serial.print(fR_blue);
  Serial.print(" G="); Serial.print(fG_blue);
  Serial.print(" B="); Serial.println(fB_blue);

  // Para cada objeto, calcula o pior ratio (a cor dominante dividida pelas outras).
  // O T precisa ser MAIOR que esse ratio pra a deteccao funcionar.
  float rR = max((float)fR_red   / fG_red,   (float)fR_red   / fB_red);
  float rG = max((float)fG_green / fR_green, (float)fG_green / fB_green);
  float rB = max((float)fB_blue  / fR_blue,  (float)fB_blue  / fG_blue);

  Serial.println("\nRATIO MAXIMO POR COR (T precisa ser > que isto):");
  Serial.print(" VERMELHO: "); Serial.println(rR, 3);
  Serial.print(" VERDE:    "); Serial.println(rG, 3);
  Serial.print(" AZUL:     "); Serial.println(rB, 3);

  float worst = max(rR, max(rG, rB));
  float t = worst + 0.03;  // pequena folga de seguranca
  if (t > 0.99) t = 0.99;

  Serial.println("\n=========================================");
  if (worst >= 1.0) {
    Serial.println("ATENCAO: Uma das cores tem ratio >= 1.0!");
    Serial.println("Isso significa que o sensor nao esta lendo");
    Serial.println("essa cor como a dominante. A logica original");
    Serial.println("NAO consegue detectar essa cor, nenhum T resolve.");
    Serial.println("Conserto fisico: melhorar luz, aproximar do sensor,");
    Serial.println("ou trocar por um objeto mais saturado.");
  } else {
    Serial.println("ALTERACAO NO CODIGO ORIGINAL:");
    Serial.println("Em decodeColor(), troque a linha:");
    Serial.println("  const float T = 0.95;");
    Serial.println("Por:");
    Serial.print("  const float T = ");
    Serial.print(t, 3);
    Serial.println(";");
  }
  Serial.println("=========================================");
}

void showMenu() {
  Serial.println("\n--- CALIBRADOR DE T ---");
  Serial.println("r = calibrar VERMELHO");
  Serial.println("g = calibrar VERDE");
  Serial.println("b = calibrar AZUL");
  Serial.println("l = leitura ao vivo");
  Serial.println("p = imprimir resultado final");
  Serial.print("Status: ");
  Serial.print(gotR ? "R[OK] " : "R[--] ");
  Serial.print(gotG ? "G[OK] " : "G[--] ");
  Serial.println(gotB ? "B[OK]" : "B[--]");
}

void setup() {
  Serial.begin(9600);
  pinMode(S0, OUTPUT); pinMode(S1, OUTPUT);
  pinMode(S2, OUTPUT); pinMode(S3, OUTPUT);
  pinMode(COLOR_OUT, INPUT);
  digitalWrite(S0, HIGH);
  digitalWrite(S1, LOW);
  delay(500);
  Serial.println("\n*** CALIBRADOR DE T ***");
  showMenu();
}

void loop() {
  if (!Serial.available()) return;
  char c = Serial.read();
  while (Serial.available()) Serial.read();

  switch (c) {
    case 'r': case 'R':
      capture("VERMELHO", fR_red, fG_red, fB_red);
      gotR = true; showMenu(); break;
    case 'g': case 'G':
      capture("VERDE", fR_green, fG_green, fB_green);
      gotG = true; showMenu(); break;
    case 'b': case 'B':
      capture("AZUL", fR_blue, fG_blue, fB_blue);
      gotB = true; showMenu(); break;
    case 'p': case 'P':
      printResults(); break;
    case 'l': case 'L': {
      Serial.println("\nLeitura ao vivo (envie qualquer tecla pra parar):");
      while (!Serial.available()) {
        long r, g, b;
        readColor(r, g, b);
        Serial.print("R="); Serial.print(r);
        Serial.print(" G="); Serial.print(g);
        Serial.print(" B="); Serial.println(b);
        delay(300);
      }
      while (Serial.available()) Serial.read();
      showMenu();
      break;
    }
  }
}