// harmonic.pde — logarithmic orbital ink constellation
// Pure Processing.h + Sokol showcase

int N = 64;
float[] px = new float[64];
float[] py = new float[64];
float[] ax = new float[64];
float[] ay = new float[64];
float[] ph = new float[64];
float[] sp = new float[64];
boolean darkMode = false;

void seedField() {
  for (int i = 0; i < N; i++) {
    float a = TWO_PI * i / (float)N;
    float r = 130.0 + 45.0 * sin(a * 3.0);
    px[i] = width * 0.5 + cos(a) * r;
    py[i] = height * 0.5 + sin(a) * r;
    ax[i] = px[i];
    ay[i] = py[i];
    ph[i] = a;
    sp[i] = 14.0 + (i % 11) * 2.5;
  }
}

void setup() {
  size(720, 445, P2D);
  frameRate(60);
  seedField();
  background(255);
}

void draw() {
  if (darkMode) {
    fill(14, 14, 14, 12);
  } else {
    fill(255, 255, 255, 12);
  }
  noStroke();
  rect(0, 0, width, height);

  float t = millis() * 0.00055;
  float mx = (mouseX > 0 || mouseY > 0) ? mouseX : width * 0.5;
  float my = (mouseX > 0 || mouseY > 0) ? mouseY : height * 0.5;
  float pull = mousePressed ? 0.52 : 0.18;

  for (int i = 0; i < N; i++) {
    float f1 = ph[i] + t * (1.0 + (i % 5) * 0.17);
    float f2 = ph[i] * 2.0 - t * 0.73;
    float ox = width * 0.5 + cos(f1) * 210.0 + cos(f2) * 78.0;
    float oy = height * 0.5 + sin(f1 * 1.5) * 125.0 + sin(f2) * 52.0;

    // mouse bends the harmonic field gently, stronger when pressed
    float tx = ox + (mx - ox) * pull;
    float ty = oy + (my - oy) * pull;

    // two-stage asymptotic logarithmic pursuit
    ax[i] += (tx - ax[i]) / sp[i];
    ay[i] += (ty - ay[i]) / sp[i];
    float prevX = px[i];
    float prevY = py[i];
    px[i] += (ax[i] - px[i]) / (sp[i] * 0.65);
    py[i] += (ay[i] - py[i]) / (sp[i] * 0.65);

    int ink = darkMode ? 235 : 15;
    stroke(ink, 110);
    strokeWeight(1.0);
    line(prevX, prevY, px[i], py[i]);

    int j = (i + 7) % N;
    float d = dist(px[i], py[i], px[j], py[j]);
    if (d < 165.0) {
      float alpha = (1.0 - d / 165.0) * 65.0;
      stroke(ink, (int)alpha);
      line(px[i], py[i], px[j], py[j]);
    }
  }

  noStroke();
  fill(darkMode ? 220 : 40);
  ellipse(mx, my, 4, 4);

  fill(darkMode ? 180 : 80);
  textSize(8);
  text("PROCESSING.H + SOKOL // HARMONIC", 12, 18);
}

void keyPressed() {
  if (key == ' ') {
    background(darkMode ? 14 : 255);
  } else if (key == 'i' || key == 'I') {
    darkMode = !darkMode;
    background(darkMode ? 14 : 255);
  } else if (key == 'r' || key == 'R') {
    seedField();
    background(darkMode ? 14 : 255);
  }
}
