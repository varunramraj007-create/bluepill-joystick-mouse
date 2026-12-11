/* replay.c - runs the scripted thumb movements through the firmware's mouse
 * code on the PC and shows what the cursor would do.
 *
 *   replay                        one line per scenario
 *   replay NAME [-o PREFIX]       NAME's cursor path to PREFIX.csv and
 *                                 PREFIX.svg (default: NAME)
 *   replay --list                 scenario names and what each one does
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sim.h"

#define SEED          12345u
#define MAX_POINTS    20000
#define SVG_SIZE      480.0
#define SVG_MARGIN    30.0

typedef struct {
    sim_point_t pts[MAX_POINTS];
    int         n;
    FILE       *csv;
} capture_t;

static void capture(const sim_point_t *p, bool sent, void *ctx)
{
    capture_t *c = ctx;

    fprintf(c->csv, "%.3f,%d,%d,%d,%d,%u,%d,%s\n", (double)p->t, p->x, p->y, p->wheel,
            p->pan, p->buttons, sent ? 1 : 0, sim_state_name(p->state));
    if (c->n < MAX_POINTS) {
        c->pts[c->n++] = *p;
    }
}

static void print_summary(void)
{
    printf("%-12s %6s %6s %6s %5s %6s %8s  %s\n", "scenario", "x", "y", "wheel", "pan", "path",
           "reports", "what");
    for (int i = 0; i < SCENARIO_COUNT; i++) {
        const scenario_t *s = &SCENARIOS[i];
        sim_result_t r = sim_run(s, SEED, NULL, NULL);

        printf("%-12s %6d %6d %6d %5d %6u %8u  %s (x %d..%d, y %d..%d)\n", s->name, r.x, r.y,
               r.wheel, r.pan, r.path, r.reports, s->what, r.min_x, r.max_x, r.min_y, r.max_y);
    }
}

static void svg_write(FILE *f, const capture_t *c, const sim_result_t *r, const char *title)
{
    double w = (double)(r->max_x - r->min_x), h = (double)(r->max_y - r->min_y);
    double span = (w > h ? w : h) > 1.0 ? (w > h ? w : h) : 1.0;
    double k = (SVG_SIZE - 2 * SVG_MARGIN) / span;

    fprintf(f, "<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"%.0f\" height=\"%.0f\" "
               "viewBox=\"0 0 %.0f %.0f\">\n", SVG_SIZE, SVG_SIZE, SVG_SIZE, SVG_SIZE);
    fprintf(f, "<rect width=\"100%%\" height=\"100%%\" fill=\"#fafafa\"/>\n");
    fprintf(f, "<text x=\"10\" y=\"20\" font-family=\"sans-serif\" font-size=\"13\">%s: "
               "%d x %d counts</text>\n", title, r->max_x - r->min_x, r->max_y - r->min_y);
    fprintf(f, "<polyline fill=\"none\" stroke=\"#1f6feb\" stroke-width=\"2\" points=\"");
    for (int i = 0; i < c->n; i++) {
        fprintf(f, "%.1f,%.1f ", SVG_MARGIN + (c->pts[i].x - r->min_x) * k,
                SVG_MARGIN + (c->pts[i].y - r->min_y) * k);
    }
    fprintf(f, "\"/>\n</svg>\n");
}

static int replay_one(const scenario_t *s, const char *prefix)
{
    char path[512];
    capture_t *c = calloc(1, sizeof(*c));

    if (c == NULL) {
        fprintf(stderr, "replay: out of memory\n");
        return 1;
    }
    snprintf(path, sizeof(path), "%s.csv", prefix);
    c->csv = fopen(path, "w");
    if (c->csv == NULL) {
        fprintf(stderr, "replay: cannot write %s\n", path);
        free(c);
        return 1;
    }
    fprintf(c->csv, "t,x,y,wheel,pan,buttons,sent,state\n");
    sim_result_t r = sim_run(s, SEED, capture, c);
    fclose(c->csv);

    snprintf(path, sizeof(path), "%s.svg", prefix);
    FILE *svg = fopen(path, "w");
    if (svg == NULL) {
        fprintf(stderr, "replay: cannot write %s\n", path);
        free(c);
        return 1;
    }
    svg_write(svg, c, &r, s->name);
    fclose(svg);
    printf("%s: x %d, y %d, wheel %d, %u reports -> %s.csv, %s.svg\n", s->name, r.x, r.y,
           r.wheel, r.reports, prefix, prefix);
    free(c);
    return 0;
}

int main(int argc, char **argv)
{
    scenarios_prepare();
    if (argc == 1) {
        print_summary();
        return 0;
    }
    if (strcmp(argv[1], "--list") == 0) {
        for (int i = 0; i < SCENARIO_COUNT; i++) {
            printf("%-14s %s\n", SCENARIOS[i].name, SCENARIOS[i].what);
        }
        return 0;
    }
    const scenario_t *s = scenario_find(argv[1]);

    if (s == NULL) {
        fprintf(stderr, "replay: no scenario \"%s\" (try --list)\n", argv[1]);
        return 2;
    }
    if (argc == 4 && strcmp(argv[2], "-o") == 0) {
        return replay_one(s, argv[3]);
    }
    if (argc != 2) {
        fprintf(stderr, "usage: replay [--list | NAME [-o PREFIX]]\n");
        return 2;
    }
    return replay_one(s, s->name);
}
