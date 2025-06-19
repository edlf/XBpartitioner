#include "background.h"

#include <math.h> // sin, cos, floor, sqrt

static const double BACKGROUND_SCROLL_SECONDS = 8.0; // To scroll one cell width (left, and as far up)
// Two ripples cross the surface: one moves points up and down by where they
// are across, a slower one sideways by where they are down. Each depends only
// on the other direction, so with these sizes no triangle folds over.
static const double BACKGROUND_WAVE_HEIGHT = 0.25;   // Of a cell, up and down
static const double BACKGROUND_WAVE_WIDTH = 0.15;    // Of a cell, sideways
static const double BACKGROUND_WAVE_LENGTH = 10.0;    // In cells
// The waves sway back and forth in place, each crest this far (of a wave
// length) to either side
static const double BACKGROUND_WAVE_SWAY = 0.5;
static const double BACKGROUND_WAVE_SECONDS = 24.0;  // For one there and back
static const double BACKGROUND_MIX_MIN = 0.01;       // Towards the accent color, darkest
static const double BACKGROUND_MIX_MAX = 0.20;       // and lightest
// How high the ripples lift the surface, of a cell (the light picks out the slopes)
static const double BACKGROUND_RIPPLE_HEIGHT = 0.5;
// The light: from the top left and in front (pointing at the surface, any length)
static const double BACKGROUND_LIGHT_X = 0.45;
static const double BACKGROUND_LIGHT_Y = 0.55;
static const double BACKGROUND_LIGHT_Z = 0.7;
// How much a slope changes the shade (1: fully towards the light is the
// lightest), and how much the ripples brighten
static const double BACKGROUND_SHADE_LIGHT = 2.5;
static const double BACKGROUND_SHADE_RIPPLE = 0.6;
static const double BACKGROUND_TWO_PI = 6.283185307179586;
// Turned clockwise around the middle of the screen; see
// BACKGROUND_DRAWN_COLUMNS for the limit
static const double BACKGROUND_TILT_DEGREES = 25.0;

// from moved amount of the way to to, rounded up when the fraction is at
// least 1 - threshold (0.5: plain rounding)
static D3DCOLOR background_mix(D3DCOLOR from, D3DCOLOR to, double amount, double threshold)
{
    int channels[3];
    for (int i = 0; i < 3; i++)
    {
        const int shift = 16 - 8 * i;
        const double f = (double)((from >> shift) & 0xFF);
        const double t = (double)((to >> shift) & 0xFF);
        const int level = (int)floor(f + (t - f) * amount + threshold);
        channels[i] = (level < 0) ? 0 : (level > 255) ? 255 : level;
    }
    return D3DCOLOR_XRGB(channels[0], channels[1], channels[2]);
}

void BuildBackgroundGradient(D3DCOLOR background, D3DCOLOR accent, DWORD *texels)
{
    for (int r = 0; r < BACKGROUND_DITHER_ROWS; r++)
    {
        DWORD *row = &texels[r * BACKGROUND_GRADIENT_WIDTH];
        const double threshold = (r + 0.5) / BACKGROUND_DITHER_ROWS;
        for (int i = 0; i < BACKGROUND_GRADIENT_SIZE; i++)
        {
            const double amount = BACKGROUND_MIX_MIN + (BACKGROUND_MIX_MAX - BACKGROUND_MIX_MIN) * i / (BACKGROUND_GRADIENT_SIZE - 1);
            row[i] = background_mix(background, accent, amount, threshold);
        }
    }
}

// Sides of the screen a point is past. Points that share one can't have
// anything visible between them.
enum ScreenSide
{
    PAST_LEFT = 1,
    PAST_RIGHT = 2,
    PAST_TOP = 4,
    PAST_BOTTOM = 8
};

struct BackgroundPoint
{
    FLOAT x, y;
    FLOAT z;        // Height, in pixels (towards the viewer)
    FLOAT ripple;   // How high the ripples are here, 0..1
    FLOAT u;        // Where it looks on the gradient (its shade)
    FLOAT dither_v; // And its rounding there, not yet wrapped
    int past;       // ScreenSide flags
};

// In wave lengths, on a sine; the sideways one slower and out of step, so the
// two never line up for long
static double background_sway(double seconds, double period, double phase)
{
    return BACKGROUND_WAVE_SWAY * sin(BACKGROUND_TWO_PI * seconds / period + phase);
}

// Rounding per pixel: (5x + 9y) mod 16, so neighbours differ a lot. Linear in
// x and y, so the GPU interpolates it; v wraps, +0.5 is a row's middle.
static FLOAT background_dither_v(FLOAT x, FLOAT y)
{
    return (5.0f * x + 9.0f * y + 0.5f) / BACKGROUND_DITHER_ROWS;
}

// The light's direction with length 1. A level surface faces it by its z.
struct LightDirection
{
    FLOAT x, y, z;
};

static LightDirection background_light()
{
    const double length =
        sqrt(BACKGROUND_LIGHT_X * BACKGROUND_LIGHT_X + BACKGROUND_LIGHT_Y * BACKGROUND_LIGHT_Y + BACKGROUND_LIGHT_Z * BACKGROUND_LIGHT_Z);
    const LightDirection light = {(FLOAT)(BACKGROUND_LIGHT_X / length), (FLOAT)(BACKGROUND_LIGHT_Y / length), (FLOAT)(BACKGROUND_LIGHT_Z / length)};
    return light;
}

struct PointNeighbours
{
    const BackgroundPoint &left, &right, &above, &below;
};

// How much the surface faces the light, plus the ripple's brightening
static FLOAT background_shade_u(const PointNeighbours &near_points, FLOAT ripple, const LightDirection &light)
{
    // The normal (cross product, towards the viewer) against the light
    const FLOAT ux = near_points.right.x - near_points.left.x;
    const FLOAT uy = near_points.right.y - near_points.left.y;
    const FLOAT uz = near_points.right.z - near_points.left.z;
    const FLOAT wx = near_points.below.x - near_points.above.x;
    const FLOAT wy = near_points.below.y - near_points.above.y;
    const FLOAT wz = near_points.below.z - near_points.above.z;
    const FLOAT nx = uy * wz - uz * wy;
    const FLOAT ny = uz * wx - ux * wz;
    const FLOAT nz = ux * wy - uy * wx;
    const FLOAT length = sqrtf(nx * nx + ny * ny + nz * nz);
    // The light: up (-y), left (-x) and out of the screen
    const FLOAT facing = (length > 0.0f) ? (nz * light.z - nx * light.x - ny * light.y) / length : 0.0f;
    // A level surface is the middle shade; slopes move it either way
    FLOAT shade = 0.5f + (FLOAT)BACKGROUND_SHADE_LIGHT * (facing - light.z) + (FLOAT)BACKGROUND_SHADE_RIPPLE * (ripple - 0.5f);
    shade = (shade < 0.0f) ? 0.0f : (shade > 1.0f) ? 1.0f : shade;

    // On the texel centers: the first at shade 0, the last at 1
    return (0.5f + shade * (BACKGROUND_GRADIENT_SIZE - 1)) / BACKGROUND_GRADIENT_WIDTH;
}

// What one frame of the mesh is built from: the cells' size, how far the
// grid has scrolled, and its tilt
struct MeshFrame
{
    double seconds;
    FLOAT width, height;
    FLOAT cell_w, cell_h;
    int scrolled_x, scrolled_y; // Whole cells
    FLOAT shift_x, shift_y;     // And the rest, in pixels
    FLOAT tilt_cos, tilt_sin;
};

static MeshFrame background_frame(FLOAT width, FLOAT height, double seconds)
{
    MeshFrame frame;
    frame.seconds = seconds;
    frame.width = width;
    frame.height = height;
    frame.cell_w = width / BACKGROUND_COLUMNS;
    frame.cell_h = height / BACKGROUND_ROWS;

    // Up as many pixels as left: 45 degrees
    const double scroll_x = seconds / BACKGROUND_SCROLL_SECONDS;
    const double scroll_y = scroll_x * frame.cell_w / frame.cell_h;
    frame.scrolled_x = (int)floor(scroll_x);
    frame.scrolled_y = (int)floor(scroll_y);
    frame.shift_x = (FLOAT)(scroll_x - frame.scrolled_x) * frame.cell_w;
    frame.shift_y = (FLOAT)(scroll_y - frame.scrolled_y) * frame.cell_h;

    const double tilt = BACKGROUND_TILT_DEGREES * BACKGROUND_TWO_PI / 360.0;
    frame.tilt_cos = (FLOAT)cos(tilt);
    frame.tilt_sin = (FLOAT)sin(tilt);
    return frame;
}

// A grid line before the tilt: its place, centered on the screen, and the
// ripple there (-1..1), which is the same along the whole line
struct GridLine
{
    FLOAT place;
    FLOAT ripple;
};

struct GridLines
{
    GridLine columns[BACKGROUND_DRAWN_COLUMNS + 1];
    GridLine rows[BACKGROUND_DRAWN_ROWS + 1];
};

// The waves stay put while the grid scrolls through them
static void place_grid_lines(const MeshFrame &frame, GridLines &lines)
{
    const double sway_y = background_sway(frame.seconds, BACKGROUND_WAVE_SECONDS, 0.0);
    for (int c = 0; c <= BACKGROUND_DRAWN_COLUMNS; c++)
    {
        lines.columns[c].place = (c - BACKGROUND_DRAWN_COLUMNS / 2) * frame.cell_w - frame.shift_x;
        lines.columns[c].ripple = (FLOAT)sin(BACKGROUND_TWO_PI * (lines.columns[c].place / (BACKGROUND_WAVE_LENGTH * frame.cell_w) - sway_y));
    }
    const double sway_x = background_sway(frame.seconds, BACKGROUND_WAVE_SECONDS * 1.4, 1.0);
    for (int r = 0; r <= BACKGROUND_DRAWN_ROWS; r++)
    {
        lines.rows[r].place = (r - BACKGROUND_DRAWN_ROWS / 2) * frame.cell_h - frame.shift_y;
        lines.rows[r].ripple = (FLOAT)sin(BACKGROUND_TWO_PI * (lines.rows[r].place / (BACKGROUND_WAVE_LENGTH * frame.cell_h) - sway_x));
    }
}

static int screen_sides_past(const MeshFrame &frame, const BackgroundPoint &point)
{
    int past = 0;
    past |= (point.x < 0.0f) ? PAST_LEFT : 0;
    past |= (point.x > frame.width) ? PAST_RIGHT : 0;
    past |= (point.y < 0.0f) ? PAST_TOP : 0;
    past |= (point.y > frame.height) ? PAST_BOTTOM : 0;
    return past;
}

// Where a row and a column cross, turned onto the screen. Its shade (u)
// comes later, from its neighbours.
static BackgroundPoint background_point(const MeshFrame &frame, const GridLine &row, const GridLine &column)
{
    const FLOAT grid_x = column.place + (FLOAT)BACKGROUND_WAVE_WIDTH * frame.cell_w * row.ripple;
    const FLOAT grid_y = row.place + (FLOAT)BACKGROUND_WAVE_HEIGHT * frame.cell_h * column.ripple;

    BackgroundPoint point;
    point.x = frame.width * 0.5f + grid_x * frame.tilt_cos - grid_y * frame.tilt_sin;
    point.y = frame.height * 0.5f + grid_x * frame.tilt_sin + grid_y * frame.tilt_cos;
    // Height: the ripple (the up and down one counts most)
    point.ripple = 0.5f + 0.325f * column.ripple + 0.175f * row.ripple;
    point.z = frame.cell_w * (FLOAT)BACKGROUND_RIPPLE_HEIGHT * point.ripple;
    point.u = 0.0f;
    point.dither_v = background_dither_v(point.x, point.y);
    point.past = screen_sides_past(frame, point);
    return point;
}

typedef BackgroundPoint BackgroundGrid[BACKGROUND_DRAWN_ROWS + 1][BACKGROUND_DRAWN_COLUMNS + 1];

static void place_background_points(const MeshFrame &frame, BackgroundGrid &points)
{
    GridLines lines;
    place_grid_lines(frame, lines);
    for (int r = 0; r <= BACKGROUND_DRAWN_ROWS; r++)
    {
        for (int c = 0; c <= BACKGROUND_DRAWN_COLUMNS; c++)
        {
            points[r][c] = background_point(frame, lines.rows[r], lines.columns[c]);
        }
    }
}

// Shade from the slope (both neighbours, so it's smooth) and the ripple
static void shade_background_points(BackgroundGrid &points)
{
    const LightDirection light = background_light();
    for (int r = 0; r <= BACKGROUND_DRAWN_ROWS; r++)
    {
        for (int c = 0; c <= BACKGROUND_DRAWN_COLUMNS; c++)
        {
            const PointNeighbours near_points = {points[r][(c > 0) ? c - 1 : c],
                                                 points[r][(c < BACKGROUND_DRAWN_COLUMNS) ? c + 1 : c],
                                                 points[(r > 0) ? r - 1 : r][c],
                                                 points[(r < BACKGROUND_DRAWN_ROWS) ? r + 1 : r][c]};
            points[r][c].u = background_shade_u(near_points, points[r][c].ripple, light);
        }
    }
}

// The visible triangles' corners, into the caller's vertices
class BackgroundMeshOutput
{
  public:
    explicit BackgroundMeshOutput(BackgroundVertex *vertices) : m_vertices(vertices), m_count(0)
    {
    }

    int Count() const
    {
        return m_count;
    }

    // Each corner keeps its own place on the gradient and the GPU blends
    // across the triangle, so the triangles don't show
    void AddTriangle(const BackgroundPoint &a, const BackgroundPoint &b, const BackgroundPoint &c)
    {
        if ((a.past & b.past & c.past) != 0)
        {
            return;
        }
        // Less whole repeats, the same for all three corners: stays exact in a float
        const FLOAT dither_base = (FLOAT)(int)a.dither_v;
        AddCorner(a, dither_base);
        AddCorner(b, dither_base);
        AddCorner(c, dither_base);
    }

  private:
    void AddCorner(const BackgroundPoint &point, FLOAT dither_base)
    {
        BackgroundVertex &vertex = m_vertices[m_count];
        vertex.x = point.x;
        vertex.y = point.y;
        vertex.z = 1.0f;
        vertex.rhw = 1.0f;
        vertex.u = point.u;
        vertex.v = point.dither_v - dither_base;
        m_count++;
    }

    BackgroundVertex *m_vertices;
    int m_count;
};

// Two triangles per cell; the diagonal alternates like a checkerboard
static void add_background_cells(const MeshFrame &frame, const BackgroundGrid &points, BackgroundMeshOutput &output)
{
    for (int r = 0; r < BACKGROUND_DRAWN_ROWS; r++)
    {
        const int row_id = frame.scrolled_y + r;
        for (int c = 0; c < BACKGROUND_DRAWN_COLUMNS; c++)
        {
            const BackgroundPoint &tl = points[r][c];
            const BackgroundPoint &tr = points[r][c + 1];
            const BackgroundPoint &bl = points[r + 1][c];
            const BackgroundPoint &br = points[r + 1][c + 1];
            if (((row_id + frame.scrolled_x + c) & 1) != 0)
            {
                output.AddTriangle(tl, tr, br);
                output.AddTriangle(br, bl, tl);
            }
            else
            {
                output.AddTriangle(tl, tr, bl);
                output.AddTriangle(br, bl, tr);
            }
        }
    }
}

int BuildBackgroundMesh(FLOAT width, FLOAT height, double seconds, BackgroundVertex *vertices)
{
    const MeshFrame frame = background_frame(width, height, seconds);
    static BackgroundGrid points; // Too big for the stack
    place_background_points(frame, points);
    shade_background_points(points);

    BackgroundMeshOutput output(vertices);
    add_background_cells(frame, points, output);
    return output.Count();
}
