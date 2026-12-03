// plosiny.pde — falling balls on movable resonant platforms
// Shorter platform = higher pitch, longer platform = deeper pitch.
// Drag middle to move · Drag endpoints to resize & tilt · Click empty space to drop ball
// [SPACE] auto-drop · [A] add bar · [D] delete bar · [S] scale/continuous · [I] invert · [R] reset

int MAX_BARS  = 16;
int MAX_BALLS = 20;

float[] bx1    = new float[16];
float[] by1    = new float[16];
float[] bx2    = new float[16];
float[] by2    = new float[16];
float[] bvib   = new float[16];
float[] bhit_t = new float[16];
float[] bhit_u = new float[16];
boolean[] bactive = new boolean[16];

float[] ballX  = new float[20];
float[] ballY  = new float[20];
float[] ballVX = new float[20];
float[] ballVY = new float[20];
float[] ballR  = new float[20];
boolean[] ballActive = new boolean[20];

float[] penta = {
  146.83, 164.81, 185.00, 220.00, 246.94,
  293.66, 329.63, 369.99, 440.00, 493.88,
  587.33, 659.25, 739.99, 880.00, 987.77,
  1174.66, 1318.51
};

float emitX = 215.0;
float emitY = 28.0;
int dropTimer = 46;
boolean autoDrop = true;
boolean pentatonic = false;
boolean darkMode = false;
boolean audioUnlocked = false;

// dragMode: 0=none, 1=ep1, 2=ep2, 3=move bar, 4=move emitter
int dragMode = 0;
int dragBar = -1;
int selectedBar = -1;
int hoverBar = -1;
float dragOffX = 0.0;
float dragOffY = 0.0;

void addBar(float x1, float y1, float x2, float y2) {
  for (int i = 0; i < MAX_BARS; i++) {
    if (!bactive[i]) {
      bx1[i] = x1; by1[i] = y1;
      bx2[i] = x2; by2[i] = y2;
      bvib[i] = 0.0;
      bhit_t[i] = 0.0;
      bhit_u[i] = 0.5;
      bactive[i] = true;
      selectedBar = i;
      return;
    }
  }
}

void spawnBall(float x, float y, float vx, float vy) {
  for (int i = 0; i < MAX_BALLS; i++) {
    if (!ballActive[i]) {
      ballX[i] = x; ballY[i] = y;
      ballVX[i] = vx; ballVY[i] = vy;
      ballR[i] = 5.5;
      ballActive[i] = true;
      return;
    }
  }
  // steal slot 0 if pool is full
  ballX[0] = x; ballY[0] = y;
  ballVX[0] = vx; ballVY[0] = vy;
  ballR[0] = 5.5;
  ballActive[0] = true;
}

float barLength(int i) {
  return dist(bx1[i], by1[i], bx2[i], by2[i]);
}

float barFreq(float len) {
  float f = constrain(48000.0 / max(len, 36.0), 110.0, 1450.0);
  if (!pentatonic) return f;
  float best = penta[0];
  float bestDiff = abs(f - best);
  for (int k = 1; k < 17; k++) {
    float d = abs(f - penta[k]);
    if (d < bestDiff) {
      bestDiff = d;
      best = penta[k];
    }
  }
  return best;
}

float distToSegment(float px, float py, float x1, float y1, float x2, float y2) {
  float dx = x2 - x1;
  float dy = y2 - y1;
  float l2 = dx * dx + dy * dy;
  if (l2 < 1.0) return dist(px, py, x1, y1);
  float u = constrain(((px - x1) * dx + (py - y1) * dy) / l2, 0.0, 1.0);
  return dist(px, py, x1 + u * dx, y1 + u * dy);
}

void resetScene() {
  for (int i = 0; i < MAX_BARS; i++) bactive[i] = false;
  for (int i = 0; i < MAX_BALLS; i++) ballActive[i] = false;

  emitX = 215.0;
  emitY = 28.0;

  // Seven cascading resonant platforms: varied lengths (68 px .. 250 px) -> bright treble to deep bass
  addBar(140, 138, 250, 166); // ~113 px (~424 Hz)
  addBar(285, 224, 355, 200); //  ~74 px (~648 Hz)
  addBar(128, 272, 290, 304); // ~165 px (~290 Hz)
  addBar(375, 286, 495, 326); // ~126 px (~380 Hz)
  addBar(455, 198, 522, 226); //  ~72 px (~666 Hz)
  addBar(508, 368, 696, 336); // ~191 px (~251 Hz)
  addBar(160, 418, 405, 430); // ~245 px (~196 Hz)

  selectedBar = -1;
  dropTimer = 48;
  spawnBall(emitX, emitY + 10.0, 0.35, 0.2);
}

void setup() {
  size(800, 494, P2D);
  frameRate(60);
  audioInit();
  resetScene();
  background(255);
}

void stepPhysics() {
  int substeps = 4;
  float g = 0.18 / float(substeps);

  for (int s = 0; s < substeps; s++) {
    for (int b = 0; b < MAX_BALLS; b++) {
      if (!ballActive[b]) continue;

      ballVY[b] += g;
      ballVX[b] *= 0.9994;
      ballVY[b] *= 0.9994;
      ballX[b] += ballVX[b] / float(substeps);
      ballY[b] += ballVY[b] / float(substeps);

      // Soft wall bounce left/right
      if (ballX[b] < ballR[b]) {
        ballX[b] = ballR[b];
        ballVX[b] = abs(ballVX[b]) * 0.8;
      } else if (ballX[b] > width - ballR[b]) {
        ballX[b] = width - ballR[b];
        ballVX[b] = -abs(ballVX[b]) * 0.8;
      }

      if (ballY[b] > height + 36.0) {
        ballActive[b] = false;
        continue;
      }

      // Platform segment collisions
      for (int i = 0; i < MAX_BARS; i++) {
        if (!bactive[i]) continue;
        float x1 = bx1[i], y1 = by1[i];
        float x2 = bx2[i], y2 = by2[i];
        float dx = x2 - x1;
        float dy = y2 - y1;
        float l2 = dx * dx + dy * dy;
        if (l2 < 1.0) continue;

        float u = constrain(((ballX[b] - x1) * dx + (ballY[b] - y1) * dy) / l2, 0.0, 1.0);
        float cx = x1 + u * dx;
        float cy = y1 + u * dy;
        float nx = ballX[b] - cx;
        float ny = ballY[b] - cy;
        float d = sqrt(nx * nx + ny * ny);
        float hitDist = ballR[b] + 3.5;

        if (d < hitDist && d > 0.0001) {
          nx /= d;
          ny /= d;
          float vn = ballVX[b] * nx + ballVY[b] * ny;

          // Push ball outside the bar
          ballX[b] = cx + nx * (hitDist + 0.2);
          ballY[b] = cy + ny * (hitDist + 0.2);

          if (vn < -0.15) {
            float impact = -vn;
            float restitution = 0.78;
            ballVX[b] -= (1.0 + restitution) * vn * nx;
            ballVY[b] -= (1.0 + restitution) * vn * ny;

            float len = sqrt(l2);
            float freq = barFreq(len);
            float dur = constrain(0.32 + (len / 360.0) * 1.45, 0.35, 1.80);
            float amp = constrain(impact * 0.13, 0.08, 0.85);
            float pan = constrain((cx / float(width)) * 2.0 - 1.0, -0.9, 0.9);
            audioTone(freq, amp, dur, pan);

            bvib[i] = constrain(impact * 2.6, 2.0, 11.0);
            bhit_t[i] = 1.0;
            bhit_u[i] = u;
          }
        }
      }
    }
  }
}

void draw() {
  int bg = darkMode ? 14 : 255;
  int ink = darkMode ? 240 : 18;
  int muted = darkMode ? 130 : 128;

  noStroke();
  fill(bg, bg, bg, 32);
  rect(0, 0, width, height);

  if (autoDrop) {
    dropTimer++;
    if (dropTimer >= 55) {
      dropTimer = 0;
      spawnBall(emitX, emitY + 10.0, 0.25 * sin(millis() * 0.0011), 0.1);
    }
  }

  stepPhysics();

  // Track hovered platform
  hoverBar = -1;
  float bestHover = 13.0;
  for (int i = 0; i < MAX_BARS; i++) {
    if (!bactive[i]) continue;
    float d = distToSegment(mouseX, mouseY, bx1[i], by1[i], bx2[i], by2[i]);
    if (d < bestHover) {
      bestHover = d;
      hoverBar = i;
    }
  }

  // Draw emitter reticle
  noFill();
  stroke(ink, 170);
  strokeWeight(1.0);
  ellipse(emitX, emitY, 16, 16);
  line(emitX, emitY + 8, emitX, emitY + 15);
  noStroke();
  fill(ink, 210);
  ellipse(emitX, emitY, 5, 5);

  // Draw platforms with bending vibration + hit ripples + Hz labels
  for (int i = 0; i < MAX_BARS; i++) {
    if (!bactive[i]) continue;

    float x1 = bx1[i], y1 = by1[i];
    float x2 = bx2[i], y2 = by2[i];
    float len = barLength(i);
    float dx = x2 - x1;
    float dy = y2 - y1;
    float nx = (len > 0.01) ? -dy / len : 0.0;
    float ny = (len > 0.01) ?  dx / len : 1.0;

    // Decaying modal string displacement
    float vibAmp = bvib[i] * sin(millis() * 0.085);
    bvib[i] *= 0.90;

    boolean activeHighlight = (i == selectedBar || i == hoverBar);
    stroke(ink, activeHighlight ? 255 : 215);
    strokeWeight(activeHighlight ? 2.6 : 1.8);

    int segs = 12;
    float prevX = x1;
    float prevY = y1;
    for (int s = 1; s <= segs; s++) {
      float t = float(s) / float(segs);
      float bow = sin(t * PI) * vibAmp;
      float px = x1 + dx * t + nx * bow;
      float py = y1 + dy * t + ny * bow;
      line(prevX, prevY, px, py);
      prevX = px;
      prevY = py;
    }

    // Endpoint handles (drag to resize + tilt)
    noFill();
    stroke(ink, activeHighlight ? 235 : 130);
    strokeWeight(1.0);
    ellipse(x1, y1, 7, 7);
    ellipse(x2, y2, 7, 7);

    // Impact ripple ring
    if (bhit_t[i] > 0.01) {
      float rx = x1 + dx * bhit_u[i];
      float ry = y1 + dy * bhit_u[i];
      float rr = 6.0 + (1.0 - bhit_t[i]) * 26.0;
      stroke(ink, (int)(bhit_t[i] * 180.0));
      strokeWeight(1.0);
      ellipse(rx, ry, rr, rr);
      bhit_t[i] *= 0.88;
    }

    // Frequency readout near midpoint (shorter = higher Hz, longer = lower Hz)
    float freq = barFreq(len);
    float mx = (x1 + x2) * 0.5;
    float my = (y1 + y2) * 0.5;
    fill(muted);
    noStroke();
    textSize(8);
    text((int)freq, mx - 10.0, my - 11.0);
  }

  // Draw balls
  noStroke();
  fill(ink);
  for (int b = 0; b < MAX_BALLS; b++) {
    if (!ballActive[b]) continue;
    ellipse(ballX[b], ballY[b], ballR[b] * 2.0, ballR[b] * 2.0);
  }

  // Minimal HUD
  fill(muted);
  textSize(8);
  text(pentatonic ? "SCALE: PENTATONIC  [S]" : "SCALE: CONTINUOUS  [S]", 12, 18);
  text(autoDrop ? "DROP: AUTO  [SPACE]" : "DROP: MANUAL  [SPACE]", 12, 30);
  if (!audioUnlocked) {
    fill(ink);
    text("CLICK OR DRAG CANVAS TO UNLOCK AUDIO", 12, height - 14);
  }
}

void mousePressed() {
  audioUnlocked = true;
  audioInit();

  // Check emitter handle first
  if (dist(mouseX, mouseY, emitX, emitY) < 18.0) {
    dragMode = 4;
    return;
  }

  // Check bar endpoints (ep1 / ep2) for resize & tilt
  for (int i = MAX_BARS - 1; i >= 0; i--) {
    if (!bactive[i]) continue;
    if (dist(mouseX, mouseY, bx1[i], by1[i]) < 14.0) {
      dragMode = 1;
      dragBar = i;
      selectedBar = i;
      return;
    }
    if (dist(mouseX, mouseY, bx2[i], by2[i]) < 14.0) {
      dragMode = 2;
      dragBar = i;
      selectedBar = i;
      return;
    }
  }

  // Check bar body to move whole platform
  for (int i = MAX_BARS - 1; i >= 0; i--) {
    if (!bactive[i]) continue;
    if (distToSegment(mouseX, mouseY, bx1[i], by1[i], bx2[i], by2[i]) < 12.0) {
      dragMode = 3;
      dragBar = i;
      selectedBar = i;
      dragOffX = mouseX;
      dragOffY = mouseY;
      return;
    }
  }

  // Empty click drops a ball immediately
  dragMode = 0;
  selectedBar = -1;
  spawnBall(mouseX, mouseY, 0.0, 0.0);
}

void mouseDragged() {
  float mx = constrain(mouseX, 12.0, width - 12.0);
  float my = constrain(mouseY, 12.0, height - 12.0);

  if (dragMode == 4) {
    emitX = constrain(mx, 24.0, width - 24.0);
    emitY = constrain(my, 18.0, 120.0);
    return;
  }

  if (dragBar < 0 || !bactive[dragBar]) return;

  if (dragMode == 1) {
    float len = dist(mx, my, bx2[dragBar], by2[dragBar]);
    if (len < 36.0) {
      float a = atan2(my - by2[dragBar], mx - bx2[dragBar]);
      bx1[dragBar] = bx2[dragBar] + cos(a) * 36.0;
      by1[dragBar] = by2[dragBar] + sin(a) * 36.0;
    } else if (len > 360.0) {
      float a = atan2(my - by2[dragBar], mx - bx2[dragBar]);
      bx1[dragBar] = bx2[dragBar] + cos(a) * 360.0;
      by1[dragBar] = by2[dragBar] + sin(a) * 360.0;
    } else {
      bx1[dragBar] = mx;
      by1[dragBar] = my;
    }
  } else if (dragMode == 2) {
    float len = dist(mx, my, bx1[dragBar], by1[dragBar]);
    if (len < 36.0) {
      float a = atan2(my - by1[dragBar], mx - bx1[dragBar]);
      bx2[dragBar] = bx1[dragBar] + cos(a) * 36.0;
      by2[dragBar] = by1[dragBar] + sin(a) * 36.0;
    } else if (len > 360.0) {
      float a = atan2(my - by1[dragBar], mx - bx1[dragBar]);
      bx2[dragBar] = bx1[dragBar] + cos(a) * 360.0;
      by2[dragBar] = by1[dragBar] + sin(a) * 360.0;
    } else {
      bx2[dragBar] = mx;
      by2[dragBar] = my;
    }
  } else if (dragMode == 3) {
    float dx = mx - dragOffX;
    float dy = my - dragOffY;
    bx1[dragBar] += dx;
    by1[dragBar] += dy;
    bx2[dragBar] += dx;
    by2[dragBar] += dy;
    dragOffX = mx;
    dragOffY = my;
  }
}

void mouseReleased() {
  dragMode = 0;
  dragBar = -1;
}

void keyPressed() {
  audioUnlocked = true;
  if (key == ' ') {
    autoDrop = !autoDrop;
  } else if (key == 's' || key == 'S') {
    pentatonic = !pentatonic;
  } else if (key == 'i' || key == 'I') {
    darkMode = !darkMode;
    background(darkMode ? 14 : 255);
  } else if (key == 'r' || key == 'R') {
    resetScene();
    background(darkMode ? 14 : 255);
  } else if (key == 'a' || key == 'A') {
    float cx = (mouseX > 30 && mouseX < width - 30) ? mouseX : width * 0.5;
    float cy = (mouseY > 30 && mouseY < height - 30) ? mouseY : height * 0.5;
    addBar(cx - 75.0, cy - 10.0, cx + 75.0, cy + 12.0);
  } else if (key == 'd' || key == 'D' || key == 8 || key == 127) {
    int victim = (selectedBar >= 0 && bactive[selectedBar]) ? selectedBar : hoverBar;
    if (victim >= 0 && bactive[victim]) {
      bactive[victim] = false;
      if (selectedBar == victim) selectedBar = -1;
    }
  }
}
