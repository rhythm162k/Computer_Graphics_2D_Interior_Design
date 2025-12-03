#include <cmath>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <GLUT/glut.h>

// ----------------- CONSTANTS ------------------
const int WIDTH = 1000;
const int HEIGHT = 600;

// ----------------- GLOBAL STATE ----------------
float fanAngle = 0.0f;
float fanSpeed = 4.0f;

float ballX = 160.0f;
int ballDir = 1;

float clockAngle = 0.0f;

bool lightOn = true;
bool curtainsOpen = true;

int tvChannel = 1; // 1,2,3
float tvAnim = 0.0f;

// ---------------- MOLE GAME STATE ----------------
int moleX = 0, moleY = 0; // spawn position (center of flat edge)
bool moleVisible = false;

float moleTimer = 0.0f;
float moleSpeed = 2000.0f;
int moleLayer = 0; // 0 = TV+cabinet, 1 = window, 2 = picture

int score = 0;

float moleRadius = 25.0f; // hitbox

int moleOrientation = 0; // 0=up, 1=right, 2=down, 3=left
int lastMoleIndex = -1;  // to avoid same spot twice in a row
int misses = 0;
bool gameOver = false;
bool inGame = false;
bool showPlayButton = true;

// ----------------- PIXEL PAINTER ----------------
void putPixel(int x, int y)
{
    glBegin(GL_POINTS);
    glVertex2i(x, y);
    glEnd();
}

// ----------------- DDA LINE --------------------
void drawLineDDA(int x1, int y1, int x2, int y2)
{
    int dx = x2 - x1;
    int dy = y2 - y1;
    int steps = std::max(std::abs(dx), std::abs(dy));

    float x = static_cast<float>(x1);
    float y = static_cast<float>(y1);

    float xInc = dx / (float)steps;
    float yInc = dy / (float)steps;

    glBegin(GL_POINTS);
    for (int i = 0; i <= steps; i++)
    {
        glVertex2i((int)std::round(x), (int)std::round(y));
        x += xInc;
        y += yInc;
    }
    glEnd();
}

// ----------------- BRESENHAM LINE --------------
void drawLineBresenham(int x1, int y1, int x2, int y2)
{
    int dx = std::abs(x2 - x1);
    int dy = std::abs(y2 - y1);
    int sx = (x1 < x2) ? 1 : -1;
    int sy = (y1 < y2) ? 1 : -1;
    int err = dx - dy;

    glBegin(GL_POINTS);
    while (true)
    {
        glVertex2i(x1, y1);
        if (x1 == x2 && y1 == y2)
            break;

        int e2 = 2 * err;
        if (e2 > -dy)
        {
            err -= dy;
            x1 += sx;
        }
        if (e2 < dx)
        {
            err += dx;
            y1 += sy;
        }
    }
    glEnd();
}

// -------------- MIDPOINT CIRCLE ----------------
void drawCircleMidpoint(int xc, int yc, int r)
{
    int x = 0;
    int y = r;
    int d = 1 - r;

    glBegin(GL_POINTS);
    while (x <= y)
    {
        glVertex2i(xc + x, yc + y);
        glVertex2i(xc - x, yc + y);
        glVertex2i(xc + x, yc - y);
        glVertex2i(xc - x, yc - y);
        glVertex2i(xc + y, yc + x);
        glVertex2i(xc - y, yc + x);
        glVertex2i(xc + y, yc - x);
        glVertex2i(xc - y, yc - x);

        if (d < 0)
        {
            d += 2 * x + 3;
        }
        else
        {
            d += 2 * (x - y) + 5;
            y--;
        }
        x++;
    }
    glEnd();
}

// ---------------- MOLE SPAWN -------------------
void spawnMole()
{
    // Compute TV rect (must match drawTV)
    int tvWidth = 240;
    int tvHeight = 140;

    int tvX1 = (WIDTH / 2) - (tvWidth / 2) + 110; // same as in drawTV
    int tvY1 = 340;
    int tvX2 = tvX1 + tvWidth;
    int tvY2 = tvY1 + tvHeight;

    // Compute cabinet rect (must match drawTVCabinet logic)
    int cw = (tvX2 - tvX1) + 120; // wider than TV by 60px each side
    int ch = 80;
    int cx = (tvX1 + tvX2) / 2;
    int cabX1 = cx - cw / 2;
    int cabX2 = cx + cw / 2;
    int cabY1 = tvY1 - 110;
    int cabY2 = cabY1 + ch;

    // Window rect (matches drawWindowAndCurtains)
    int winX1 = 100, winY1 = 320;
    int winX2 = 330, winY2 = 520;

    // Picture rect (matches drawPicture)
    int picX1 = 150, picY1 = 200;
    int picX2 = 280, picY2 = 280;

    struct MoleSpot
    {
        int x, y;
        int layer;
        int orientation; // 0=up, 1=right, 2=down, 3=left
    };

    // Only on straight, non-moving edges:
    // TV + cabinet + window + picture
    MoleSpot spots[] = {
        // ---- TV + CABINET (layer 0) ----

        // Top edge of TV (center) - Diglett popping upwards
        {(tvX1 + tvX2) / 2, tvY2, 0, 0},

        // Left side of cabinet (middle) - Diglett facing left
        {cabX1, (cabY1 + cabY2) / 2, 0, 3},

        // Right side of cabinet (middle) - Diglett facing right
        {cabX2, (cabY1 + cabY2) / 2, 0, 1},

        // ---- WINDOW (layer 1) ----

        // Bottom edge center (popping downward)
        {(winX1 + winX2) / 2, winY1, 1, 2},

        // Top edge center (popping upward)
        {(winX1 + winX2) / 2, winY2, 1, 0},

        // Left edge middle (facing left)
        {winX1, (winY1 + winY2) / 2, 1, 3},

        // Right edge middle (facing right)
        {winX2, (winY1 + winY2) / 2, 1, 1},

        // ---- PICTURE (layer 2) ----

        // Bottom edge center (popping downward)
        {(picX1 + picX2) / 2, picY1, 2, 2},

        // Top edge center (popping upward)
        {(picX1 + picX2) / 2, picY2, 2, 0},

        // Left edge middle (facing left)
        {picX1, (picY1 + picY2) / 2, 2, 3},

        // Right edge middle (facing right)
        {picX2, (picY1 + picY2) / 2, 2, 1}};

    int count = sizeof(spots) / sizeof(spots[0]);

    int idx;
    // avoid same position twice in a row
    do
    {
        idx = rand() % count;
    } while (idx == lastMoleIndex);

    lastMoleIndex = idx;

    moleX = spots[idx].x;
    moleY = spots[idx].y;
    moleLayer = spots[idx].layer;
    moleOrientation = spots[idx].orientation;

    moleVisible = true;
    moleTimer = glutGet(GLUT_ELAPSED_TIME);
}

void drawPlayButton()
{
    if (!showPlayButton)
        return;

    int bw = 160, bh = 50;
    int bx1 = WIDTH - bw - 20;
    int by1 = 20;
    int bx2 = bx1 + bw;
    int by2 = by1 + bh;

    // Background
    glColor3f(0.2f, 0.2f, 0.4f);
    glBegin(GL_QUADS);
    glVertex2i(bx1, by1);
    glVertex2i(bx2, by1);
    glVertex2i(bx2, by2);
    glVertex2i(bx1, by2);
    glEnd();

    // Border
    glColor3f(1, 1, 1);
    glLineWidth(2);
    glBegin(GL_LINE_LOOP);
    glVertex2i(bx1, by1);
    glVertex2i(bx2, by1);
    glVertex2i(bx2, by2);
    glVertex2i(bx1, by2);
    glEnd();

    // Text centered
    const char *msg = "Play Game";

    int textWidth = 0;
    for (int i = 0; msg[i] != '\0'; i++)
        textWidth += glutBitmapWidth(GLUT_BITMAP_HELVETICA_18, msg[i]);

    int tx = bx1 + (bw / 2) - (textWidth / 2);
    int ty = by1 + (bh / 2) - 5;

    glRasterPos2i(tx, ty);
    for (int i = 0; msg[i] != '\0'; i++)
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, msg[i]);
}

// ---------------- SCOREBOARD -------------------
void drawScore()
{
    glColor3f(0, 0, 0);
    glRasterPos2i(20, HEIGHT - 30);

    char buffer[50];
    snprintf(buffer, sizeof(buffer), "Score: %d", score);

    for (int i = 0; buffer[i] != '\0'; i++)
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, buffer[i]);
}

// ---------------- ROOM & BACKGROUND ------------
void drawFloorAndWall()
{
    // Wall (top part)
    glBegin(GL_QUADS);
    glColor3f(0.88f, 0.9f, 0.95f);
    glVertex2i(0, 150);
    glVertex2i(WIDTH, 150);
    glColor3f(0.96f, 0.97f, 1.0f);
    glVertex2i(WIDTH, HEIGHT);
    glVertex2i(0, HEIGHT);
    glEnd();

    // Floor (bottom)
    glBegin(GL_QUADS);
    glColor3f(0.64f, 0.55f, 0.45f);
    glVertex2i(0, 0);
    glVertex2i(WIDTH, 0);
    glColor3f(0.55f, 0.45f, 0.35f);
    glVertex2i(WIDTH, 150);
    glVertex2i(0, 150);
    glEnd();

    // Floor tiles with DDA lines
    glColor3f(0.45f, 0.38f, 0.3f);
    for (int x = 0; x <= WIDTH; x += 40)
    {
        drawLineDDA(x, 150, x + 80, 0);
    }

    // Carpet in the middle
    glColor3f(0.25f, 0.18f, 0.35f);
    glBegin(GL_QUADS);
    glVertex2i(200, 40);
    glVertex2i(800, 40);
    glVertex2i(760, 130);
    glVertex2i(240, 130);
    glEnd();
}

// ---------------- WINDOW & CURTAINS -------------
void drawWindowAndCurtains()
{
    int x1 = 100, y1 = 320;
    int x2 = 330, y2 = 520;

    // Window glass
    glColor3f(0.7f, 0.85f, 1.0f);
    glBegin(GL_QUADS);
    glVertex2i(x1, y1);
    glVertex2i(x2, y1);
    glVertex2i(x2, y2);
    glVertex2i(x1, y2);
    glEnd();

    // Window frame (Bresenham)
    glColor3f(0.3f, 0.22f, 0.15f);
    drawLineBresenham(x1, y1, x2, y1);
    drawLineBresenham(x2, y1, x2, y2);
    drawLineBresenham(x2, y2, x1, y2);
    drawLineBresenham(x1, y2, x1, y1);
    drawLineBresenham((x1 + x2) / 2, y1, (x1 + x2) / 2, y2);
    drawLineBresenham(x1, (y1 + y2) / 2, x2, (y1 + y2) / 2);

    // Curtain rail
    glColor3f(0.2f, 0.2f, 0.2f);
    glBegin(GL_LINES);
    glVertex2i(x1 - 10, y2 + 10);
    glVertex2i(x2 + 10, y2 + 10);
    glEnd();

    // Curtains
    if (curtainsOpen)
    {
        // ===== OPEN CURTAINS =====
        // Curtain color
        glColor3f(0.90f, 0.40f, 0.50f);

        // Left curtain (open)
        glBegin(GL_QUADS);
        glVertex2i(x1 - 10, y1);
        glVertex2i(x1 + 20, y1);
        glVertex2i(x1 + 60, y2 + 10);
        glVertex2i(x1 - 10, y2 + 10);
        glEnd();

        // Right curtain (open)
        glBegin(GL_QUADS);
        glVertex2i(x2 - 20, y1);
        glVertex2i(x2 + 10, y1);
        glVertex2i(x2 + 10, y2 + 10);
        glVertex2i(x2 - 60, y2 + 10);
        glEnd();

        // ===================================
        //        CURTAIN CREASE LINES
        // ===================================
        glColor3f(0.75f, 0.25f, 0.35f); // darker red

        // ---- Left Curtain Crease Lines ----
        for (int i = 1; i <= 3; i++)
        {
            // Bottom edge interpolation
            float t = i / 4.0f;
            int bx = (int)((x1 - 10) * (1 - t) + (x1 + 20) * t);
            int by = y1;

            // Top slanted edge interpolation
            int tx = (int)((x1 - 10) * (1 - t) + (x1 + 60) * t);
            int ty = y2 + 10;

            glBegin(GL_LINES);
            glVertex2i(bx, by);
            glVertex2i(tx, ty);
            glEnd();
        }

        // ---- Right Curtain Crease Lines ----
        for (int i = 1; i <= 3; i++)
        {
            float t = i / 4.0f;

            // Bottom edge interpolation
            int bx = (int)((x2 - 20) * (1 - t) + (x2 + 10) * t);
            int by = y1;

            // Top slanted edge interpolation
            int tx = (int)((x2 - 60) * (1 - t) + (x2 + 10) * t);
            int ty = y2 + 10;

            glBegin(GL_LINES);
            glVertex2i(bx, by);
            glVertex2i(tx, ty);
            glEnd();
        }
    }
    else
    {
        // Closed curtain over window
        glColor3f(0.9f, 0.4f, 0.5f);
        glBegin(GL_QUADS);
        glVertex2i(x1 - 5, y1);
        glVertex2i(x2 + 5, y1);
        glVertex2i(x2 + 5, y2 + 10);
        glVertex2i(x1 - 5, y2 + 10);
        glEnd();
    }
}

// ---------------- TV CABINET --------------------
void drawTVCabinet(int tvX1, int tvX2, int tvBottomY)
{
    // Cabinet dimensions
    int cw = (tvX2 - tvX1) + 120; // wider than TV by 60px on each side
    int ch = 80;                  // height of cabinet

    // Center align cabinet under TV
    int cx = (tvX1 + tvX2) / 2; // TV horizontal center
    int x1 = cx - cw / 2;
    int x2 = cx + cw / 2;

    int y1 = tvBottomY - 110; // place cabinet under TV
    int y2 = y1 + ch;

    // ===== Main cabinet body =====
    glColor3f(0.35f, 0.22f, 0.18f); // dark wood
    glBegin(GL_QUADS);
    glVertex2i(x1, y1);
    glVertex2i(x2, y1);
    glVertex2i(x2, y2);
    glVertex2i(x1, y2);
    glEnd();

    // ===== Top surface =====
    glColor3f(0.28f, 0.18f, 0.15f);
    glBegin(GL_QUADS);
    glVertex2i(x1, y2);
    glVertex2i(x2, y2);
    glVertex2i(x2 - 20, y2 + 12);
    glVertex2i(x1 + 20, y2 + 12);
    glEnd();

    // ===== Shelves inside cabinet =====
    int innerX1 = x1 + 20;
    int innerX2 = x2 - 20;
    int innerY1 = y1 + 15;
    int innerY2 = y2 - 10;

    // shelf divider (middle vertical)
    glColor3f(0.28f, 0.18f, 0.14f);
    glBegin(GL_QUADS);
    glVertex2i((innerX1 + innerX2) / 2 - 5, innerY1);
    glVertex2i((innerX1 + innerX2) / 2 + 5, innerY1);
    glVertex2i((innerX1 + innerX2) / 2 + 5, innerY2);
    glVertex2i((innerX1 + innerX2) / 2 - 5, innerY2);
    glEnd();

    // ===== Left shelf books =====
    int bx = innerX1 + 5;
    int by = innerY1;

    int bw = 18;
    int bh[] = {40, 55, 48};

    float colors[][3] = {
        {0.75f, 0.2f, 0.25f},
        {0.25f, 0.45f, 0.85f},
        {0.9f, 0.85f, 0.35f}};

    for (int i = 0; i < 3; i++)
    {
        glColor3f(colors[i][0], colors[i][1], colors[i][2]);
        glBegin(GL_QUADS);
        glVertex2i(bx, by);
        glVertex2i(bx + bw, by);
        glVertex2i(bx + bw, by + bh[i]);
        glVertex2i(bx, by + bh[i]);
        glEnd();
        bx += bw + 6;
    }

    // ===== Right shelf box =====
    glColor3f(0.85f, 0.78f, 0.45f);
    glBegin(GL_QUADS);
    glVertex2i(innerX2 - 70, innerY1);
    glVertex2i(innerX2 - 10, innerY1);
    glVertex2i(innerX2 - 10, innerY1 + 40);
    glVertex2i(innerX2 - 70, innerY1 + 40);
    glEnd();
}

// ---------------- TABLE -------------------------
void drawTable()
{
    // Top (slanted a bit for fake perspective)
    glColor3f(0.45f, 0.25f, 0.1f);
    glBegin(GL_QUADS);
    glVertex2i(260, 180);
    glVertex2i(460, 180);
    glVertex2i(440, 150);
    glVertex2i(280, 150);
    glEnd();

    // Legs
    glBegin(GL_QUADS);
    glVertex2i(280, 150);
    glVertex2i(295, 150);
    glVertex2i(295, 100);
    glVertex2i(280, 100);

    glVertex2i(425, 150);
    glVertex2i(440, 150);
    glVertex2i(440, 100);
    glVertex2i(425, 100);
    glEnd();

    // Simple table centerpiece (vase using circle algorithm)
    int xc = 360, yc = 195;
    glColor3f(0.9f, 0.9f, 1.0f);
    drawCircleMidpoint(xc, yc, 12);
}

// ---------------- TV & SHELF --------------------
void drawTV()
{
    // Smaller TV shifted slightly to the right
    int tvWidth = 240;
    int tvHeight = 140;

    int x1 = (WIDTH / 2) - (tvWidth / 2) + 110; // shift right
    int y1 = 340;                               // bottom
    int x2 = x1 + tvWidth;
    int y2 = y1 + tvHeight;

    // Cabinet beneath
    drawTVCabinet(x1, x2, y1);

    // --- TV FRAME (outer black border) ---
    glColor3f(0.05f, 0.05f, 0.05f);
    glBegin(GL_QUADS);
    glVertex2i(x1, y1);
    glVertex2i(x2, y1);
    glVertex2i(x2, y2);
    glVertex2i(x1, y2);
    glEnd();

    // --- INTERNAL SCREEN EXACTLY FITTING FRAME ---
    int pad = 12; // consistent padding
    int sx1 = x1 + pad;
    int sy1 = y1 + pad;
    int sx2 = x2 - pad;
    int sy2 = y2 - pad;

    int sw = sx2 - sx1;
    int sh = sy2 - sy1;

    // Screen background
    glColor3f(0.02f, 0.02f, 0.02f);
    glBegin(GL_QUADS);
    glVertex2i(sx1, sy1);
    glVertex2i(sx2, sy1);
    glVertex2i(sx2, sy2);
    glVertex2i(sx1, sy2);
    glEnd();

    // === TV ANIMATED CONTENT ===
    glPushMatrix();
    glTranslatef(sx1, sy1, 0); // draw relative to screen

    if (tvChannel == 1)
    {
        //-------------------------
        // CHANNEL 1: MOVING BARS
        //-------------------------
        glColor3f(0.3f, 0.6f, 1.0f);
        int barW = 22; // narrow bar so it fits cleanly
        int offset = ((int)tvAnim) % (barW * 2);

        glBegin(GL_QUADS);
        for (int x = -barW * 2; x < sw + barW * 2; x += barW * 2)
        {
            int bx1 = x + offset;
            int bx2 = bx1 + barW;

            // HARD CLIPPING (bars never exceed screen)
            if (bx1 < 0)
                bx1 = 0;
            if (bx2 > sw)
                bx2 = sw;

            if (bx1 < bx2)
            {
                glVertex2i(bx1, 0);
                glVertex2i(bx2, 0);
                glVertex2i(bx2, sh);
                glVertex2i(bx1, sh);
            }
        }
        glEnd();
    }
    else if (tvChannel == 2)
    {
        //-------------------------
        // CHANNEL 2: BOUNCING SQUARE
        //-------------------------
        glColor3f(0.9f, 0.3f, 0.3f);
        int size = 45;

        int px = (sw - size) / 2 + (int)(60 * sin(tvAnim * 0.05));
        int py = (sh - size) / 2 + (int)(50 * cos(tvAnim * 0.04));

        // clamp inside
        if (px < 0)
            px = 0;
        if (px + size > sw)
            px = sw - size;
        if (py < 0)
            py = 0;
        if (py + size > sh)
            py = sh - size;

        glBegin(GL_QUADS);
        glVertex2i(px, py);
        glVertex2i(px + size, py);
        glVertex2i(px + size, py + size);
        glVertex2i(px, py + size);
        glEnd();
    }
    else
    {
        //-------------------------
        // CHANNEL 3: SCANLINES
        //-------------------------
        glColor3f(0.1f, 0.8f, 0.4f);
        glBegin(GL_LINES);
        for (int y = 0; y < sh; y += 4)
        {
            glVertex2i(0, y + (int(tvAnim) % 4));
            glVertex2i(sw, y + (int(tvAnim) % 4));
        }
        glEnd();
    }

    glPopMatrix();
}

// ---------------- WALL CLOCK --------------------
void drawClock()
{
    int xc = 830, yc = 460;
    int r = 45;

    // Clock face
    glColor3f(1.0f, 1.0f, 1.0f);
    glBegin(GL_POLYGON);
    for (int i = 0; i < 360; i++)
    {
        float rad = i * 3.14159f / 180.0f;
        glVertex2f(xc + r * std::cos(rad), yc + r * std::sin(rad));
    }
    glEnd();

    // Outline via midpoint circle
    glColor3f(0.0f, 0.0f, 0.0f);
    drawCircleMidpoint(xc, yc, r);

    // Center
    glPointSize(4.0f);
    glBegin(GL_POINTS);
    glVertex2i(xc, yc);
    glEnd();

    // Hand (rotation)
    glPushMatrix();
    glTranslatef((float)xc, (float)yc, 0.0f);
    glRotatef(clockAngle, 0.0f, 0.0f, 1.0f);
    glBegin(GL_LINES);
    glVertex2f(0.0f, 0.0f);
    glVertex2f(0.0f, (float)r - 8.0f);
    glEnd();
    glPopMatrix();
}

// ---------------- CEILING FAN -------------------
void drawFan()
{
    float cx = WIDTH / 2.0f;
    float cy = HEIGHT - 80.0f;

    // Rod
    glColor3f(0.2f, 0.2f, 0.2f);
    glBegin(GL_LINES);
    glVertex2f(cx, HEIGHT);
    glVertex2f(cx, cy);
    glEnd();

    glPushMatrix();
    glTranslatef(cx, cy, 0.0f);
    glRotatef(fanAngle, 0.0f, 0.0f, 1.0f);

    // Blades
    glColor3f(0.1f, 0.1f, 0.1f);
    glBegin(GL_QUADS);
    glVertex2f(-90, -8);
    glVertex2f(90, -8);
    glVertex2f(90, 8);
    glVertex2f(-90, 8);

    glVertex2f(-8, -90);
    glVertex2f(8, -90);
    glVertex2f(8, 90);
    glVertex2f(-8, 90);
    glEnd();

    glPopMatrix();
}

// ---------------- LAMP & LIGHT ------------------
void drawLampAndLight()
{
    // Table lamp location
    int baseX = 360;
    int baseY = 180;

    // ===== STEM =====
    glColor3f(0.30f, 0.30f, 0.30f);
    glBegin(GL_QUADS);
    glVertex2i(baseX - 3, baseY);
    glVertex2i(baseX + 3, baseY);
    glVertex2i(baseX + 3, baseY + 28);
    glVertex2i(baseX - 3, baseY + 28);
    glEnd();

    // ===== SHADE =====
    int shadeTopY = baseY + 52;
    glColor3f(0.88f, 0.78f, 0.60f);
    glBegin(GL_QUADS);
    glVertex2i(baseX - 18, baseY + 28);
    glVertex2i(baseX + 18, baseY + 28);
    glVertex2i(baseX + 25, shadeTopY);
    glVertex2i(baseX - 25, shadeTopY);
    glEnd();

    // ===== LIGHT RAYS =====
    if (lightOn)
    {
        glColor3f(1.0f, 0.95f, 0.7f); // warm light color

        int cx = baseX; // lamp center for rays
        int cy = baseY + 40;

        int radius = 70; // size of glow ring

        // Draw lines every 8 degrees (45 rays)
        for (int angle = 0; angle < 360; angle += 8)
        {
            float rad = angle * 3.14159f / 180.0f;

            int px = cx + radius * cos(rad);
            int py = cy + radius * sin(rad);

            glBegin(GL_LINES);
            glVertex2i(cx, cy);
            glVertex2i(px, py);
            glEnd();
        }
    }
}

// ---------------- MOVING BALL -------------------
void drawBall()
{
    glPushMatrix();
    glTranslatef(ballX, 160.0f, 0.0f); // slightly above floor

    glColor3f(0.1f, 0.3f, 0.8f);
    glBegin(GL_POLYGON);
    int r = 20;
    for (int i = 0; i < 360; i++)
    {
        float rad = i * 3.14159f / 180.0f;
        glVertex2f(r * std::cos(rad), r * std::sin(rad));
    }
    glEnd();

    glPopMatrix();
}

// ---------------- WALL PICTURE ------------------
void drawPicture()
{
    int x1 = 150, y1 = 200;
    int x2 = 280, y2 = 280;

    // Frame
    glColor3f(0.3f, 0.2f, 0.1f);
    drawLineBresenham(x1, y1, x2, y1);
    drawLineBresenham(x2, y1, x2, y2);
    drawLineBresenham(x2, y2, x1, y2);
    drawLineBresenham(x1, y2, x1, y1);

    // Simple mountain picture
    glColor3f(0.7f, 0.9f, 1.0f);
    glBegin(GL_QUADS);
    glVertex2i(x1 + 2, y1 + 2);
    glVertex2i(x2 - 2, y1 + 2);
    glVertex2i(x2 - 2, y2 - 2);
    glVertex2i(x1 + 2, y2 - 2);
    glEnd();

    glColor3f(0.3f, 0.7f, 0.3f);
    glBegin(GL_TRIANGLES);
    glVertex2i((x1 + x2) / 2, y2 - 5);
    glVertex2i(x1 + 5, y1 + 5);
    glVertex2i(x2 - 5, y1 + 5);
    glEnd();
}

// ---------------- DIGLETT MOLE ------------------
void drawMole()
{
    if (!moleVisible)
        return;

    int w = 50;     // width of mole head
    int h = 40;     // height of mole head
    int flatH = 12; // flat part height

    glPushMatrix();

    // move origin to mole position (center of flat edge)
    glTranslatef((float)moleX, (float)moleY, 0.0f);

    // orientation: 0=up,1=right,2=down,3=left
    if (moleOrientation == 1)
        glRotatef(-90.0f, 0.0f, 0.0f, 1.0f);
    else if (moleOrientation == 2)
        glRotatef(180.0f, 0.0f, 0.0f, 1.0f);
    else if (moleOrientation == 3)
        glRotatef(90.0f, 0.0f, 0.0f, 1.0f);
    // 0 = no rotation (up)

    // Now draw mole in local coordinates where:
    // flat side is from (-w/2, 0) to (w/2, 0)

    // ----- BODY (flat bottom) -----
    glColor3f(0.55f, 0.35f, 0.20f);
    glBegin(GL_QUADS);
    glVertex2i(-w / 2, 0);
    glVertex2i(w / 2, 0);
    glVertex2i(w / 2, flatH);
    glVertex2i(-w / 2, flatH);
    glEnd();

    // ----- ROUND TOP (semi-circle) -----
    glBegin(GL_POLYGON);
    for (int i = 0; i <= 180; i++)
    {
        float rad = i * 3.14159f / 180.0f;
        glVertex2f((float)((w / 2) * cos(rad)),
                   (float)(flatH + h * sin(rad)));
    }
    glEnd();

    // ----- EYES -----
    glColor3f(0, 0, 0);
    glPointSize(6);
    glBegin(GL_POINTS);
    glVertex2i(-10, flatH + 15);
    glVertex2i(10, flatH + 15);
    glEnd();

    // ----- NOSE -----
    glColor3f(0.95f, 0.6f, 0.65f);
    glBegin(GL_POLYGON);
    for (int i = 0; i < 360; i++)
    {
        float rad = i * 3.14159f / 180.0f;
        glVertex2f((float)(7 * cos(rad)),
                   (float)(flatH + 5 + 5 * sin(rad)));
    }
    glEnd();

    glPopMatrix();
}

void drawMisses()
{
    glColor3f(0.6f, 0, 0);
    glRasterPos2i(20, HEIGHT - 60);

    char buffer[50];
    snprintf(buffer, sizeof(buffer), "Misses: %d / 3", misses);

    for (int i = 0; buffer[i] != '\0'; i++)
        glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, buffer[i]);
}

void drawGameOver()
{
    if (!gameOver)
        return;

    int boxW = 340;
    int boxH = 160;

    int bx1 = (WIDTH / 2) - boxW / 2;
    int by1 = (HEIGHT / 2) - boxH / 2;
    int bx2 = bx1 + boxW;
    int by2 = by1 + boxH;

    // -----------------------------
    //  BACKGROUND (semi-transparent)
    // -----------------------------
    glColor4f(0.0f, 0.0f, 0.0f, 0.70f);
    glBegin(GL_QUADS);
    glVertex2i(bx1, by1);
    glVertex2i(bx2, by1);
    glVertex2i(bx2, by2);
    glVertex2i(bx1, by2);
    glEnd();

    // -----------------------------
    //        BORDER
    // -----------------------------
    glColor3f(1, 1, 1);
    glLineWidth(3);
    glBegin(GL_LINE_LOOP);
    glVertex2i(bx1, by1);
    glVertex2i(bx2, by1);
    glVertex2i(bx2, by2);
    glVertex2i(bx1, by2);
    glEnd();

    // -----------------------------
    // TEXT CENTERING FUNCTION
    // -----------------------------
    auto drawCenteredText = [&](const char *text, int y)
    {
        // compute pixel width of string
        int width = 0;
        for (int i = 0; text[i] != '\0'; i++)
            width += glutBitmapWidth(GLUT_BITMAP_HELVETICA_18, text[i]);

        int startX = (WIDTH / 2) - (width / 2);

        glRasterPos2i(startX, y);
        for (int i = 0; text[i] != '\0'; i++)
            glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, text[i]);
    };

    // Draw texts vertically aligned
    drawCenteredText("GAME OVER", HEIGHT / 2 + 25);
    drawCenteredText("Press R to Restart | Press E to Exit", HEIGHT / 2 - 15);
}

// ---------------- DISPLAY -----------------------
void display()
{
    glClear(GL_COLOR_BUFFER_BIT);

    // ALWAYS draw room (interior)
    drawFloorAndWall();
    drawPicture();
    drawWindowAndCurtains();
    drawTV();
    drawBall();
    drawTable();
    drawClock();
    drawFan();
    drawLampAndLight();

    // INTERIOR MODE (no game objects)
    if (!inGame)
    {
        drawPlayButton(); // show start button
        glutSwapBuffers();
        return;
    }

    // GAME MODE (show Diglett + scores)
    if (moleVisible && moleLayer == 2)
        drawMole();
    if (moleVisible && moleLayer == 1)
        drawMole();
    if (moleVisible && moleLayer == 0)
        drawMole();

    drawScore();
    drawMisses();
    drawGameOver();

    glutSwapBuffers();
}

// ---------------- UPDATE (ANIMATION) ------------
void update(int value)
{
    // Fan rotation
    fanAngle += fanSpeed;
    if (fanAngle >= 360.0f)
        fanAngle -= 360.0f;

    // Clock hand (continuous rotation)
    clockAngle -= 2.0f;
    if (clockAngle <= -360.0f)
        clockAngle += 360.0f;

    // Ball motion (left-right)
    ballX += ballDir * 3.0f;
    if (ballX > 780.0f)
        ballDir = -1;
    if (ballX < 220.0f)
        ballDir = 1;

    // TV animation
    tvAnim += 2.0f;
    if (tvAnim > 10000.0f)
        tvAnim = 0.0f;

    // -------- Mole Timing Logic --------
    if (!moleVisible)
    {
        // random chance to spawn, slow at first
        if (rand() % 100 < 2) // 2% chance each frame
            spawnMole();
    }
    else
    {
        // check if mole timeout exceeded
        float now = glutGet(GLUT_ELAPSED_TIME);
        if (now - moleTimer > moleSpeed)
        {
            if (!gameOver)
                misses++;

            moleVisible = false;

            moleSpeed *= 0.95f;
            if (moleSpeed < 400)
                moleSpeed = 400;

            // Game over check
            if (misses >= 3)
                gameOver = true;
        }
    }

    glutPostRedisplay();
    glutTimerFunc(16, update, 0); // ~60 FPS
}

// ---------------- KEYBOARD INPUT ----------------
void keyboard(unsigned char key, int x, int y)
{
    switch (key)
    {
    case 27: // ESC
        std::exit(0);
        break;
    case 'l':
    case 'L':
        lightOn = !lightOn;
        break;
    case 'c':
    case 'C':
        curtainsOpen = !curtainsOpen;
        break;
    case 'f':
    case 'F':
        fanSpeed += 1.0f;
        if (fanSpeed > 20.0f)
            fanSpeed = 20.0f;
        break;
    case 'g':
    case 'G':
        fanSpeed -= 1.0f;
        if (fanSpeed < 0.0f)
            fanSpeed = 0.0f;
        break;
    case '1':
        tvChannel = 1;
        break;
    case '2':
        tvChannel = 2;
        break;
    case '3':
        tvChannel = 3;
        break;
    case 'r':
    case 'R':
        if (gameOver)
        {
            gameOver = false;
            score = 0;
            misses = 0;
            moleSpeed = 2000;
            moleVisible = false;
        }
        break;

    case 'e':
    case 'E':
        if (inGame)
        {
            inGame = false;
            showPlayButton = true;
            moleVisible = false;
            gameOver = false;
        }
        break;

    default:
        break;
    }
    glutPostRedisplay();
}

// ---------------- diglett (WHACK) -----------------
void mouse(int button, int state, int x, int y)
{
    // ---- CLICKING PLAY BUTTON ----
    if (!inGame && button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
    {
        int clickX = x;
        int clickY = HEIGHT - y;

        int bw = 160, bh = 50;
        int bx1 = WIDTH - bw - 20;
        int by1 = 20;
        int bx2 = bx1 + bw;
        int by2 = by1 + bh;

        if (clickX >= bx1 && clickX <= bx2 && clickY >= by1 && clickY <= by2)
        {
            inGame = true;
            showPlayButton = false;
            score = 0;
            misses = 0;
            gameOver = false;
            moleVisible = false;
            moleSpeed = 2000;
            return;
        }
    }

    // ---- CLICKING DIGLETT DURING GAME ----
    if (inGame && !gameOver && moleVisible &&
        button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
    {
        int clickX = x;
        int clickY = HEIGHT - y;

        int hx = moleX;
        int hy = moleY;

        int w = 50;
        int h = 40;
        int flatH = 12;

        bool hit = false;

        if (moleOrientation == 0)
        {
            if (clickX >= hx - w / 2 && clickX <= hx + w / 2 &&
                clickY >= hy && clickY <= hy + h + flatH)
                hit = true;
        }
        else if (moleOrientation == 1)
        {
            if (clickX >= hx && clickX <= hx + h + flatH &&
                clickY >= hy - w / 2 && clickY <= hy + w / 2)
                hit = true;
        }
        else if (moleOrientation == 2)
        {
            if (clickX >= hx - w / 2 && clickX <= hx + w / 2 &&
                clickY >= hy - (h + flatH) && clickY <= hy)
                hit = true;
        }
        else if (moleOrientation == 3)
        {
            if (clickX >= hx - (h + flatH) && clickX <= hx &&
                clickY >= hy - w / 2 && clickY <= hy + w / 2)
                hit = true;
        }

        if (hit)
        {
            score++;
            moleVisible = false;
            return;
        }
    }
}

// ---------------- INIT --------------------------
void init()
{
    glClearColor(0.7f, 0.75f, 0.88f, 1.0f); // background
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    gluOrtho2D(0, WIDTH, 0, HEIGHT);
    glMatrixMode(GL_MODELVIEW);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

// ---------------- MAIN --------------------------
int main(int argc, char **argv)
{
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB);
    glutInitWindowSize(WIDTH, HEIGHT);
    glutInitWindowPosition(100, 50);
    glutCreateWindow("Interior Design - Advanced 2D CG Project + Whack-a-Mole");
    glutMouseFunc(mouse);

    init();
    glutDisplayFunc(display);
    glutKeyboardFunc(keyboard);
    glutTimerFunc(0, update, 0);

    glutMainLoop();
    return 0;
}
