#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <string>
#include <vector>

namespace {
using board_type = std::array<char, 64>;
struct chess_move { int from; int to; };
board_type board;
bool white_turn = true;
int selected = -1;
std::vector<chess_move> choices;
bool finished = false;
std::string status = "white to move";
SDL_Window* window = nullptr;
SDL_Renderer* renderer = nullptr;
TTF_Font* font = nullptr;
constexpr int tile = 88;
constexpr int origin_x = 28;
constexpr int origin_y = 92;

bool white_piece(char p) { return p >= 'a' && p <= 'z'; }
bool black_piece(char p) { return p >= 'A' && p <= 'Z'; }
bool side(char p, bool white) { return white ? white_piece(p) : black_piece(p); }
char kind(char p) { return static_cast<char>(std::tolower(static_cast<unsigned char>(p))); }
int file_of(int s) { return s % 8; }
int rank_of(int s) { return s / 8; }
bool inside(int f, int r) { return f >= 0 && f < 8 && r >= 0 && r < 8; }
int at(int f, int r) { return r * 8 + f; }

void reset() {
    const char* rows[] = {"RNBQKBNR", "PPPPPPPP", "........", "........", "........", "........", "pppppppp", "rnbqkbnr"};
    for (int r = 0; r < 8; ++r) for (int f = 0; f < 8; ++f) board[at(f, r)] = rows[r][f] == '.' ? 0 : rows[r][f];
    white_turn = true;
    selected = -1;
    choices.clear();
    finished = false;
    status = "white to move";
}

bool attacked(int target, bool by_white) {
    int tf = file_of(target), tr = rank_of(target);
    int pawn_rank = tr + (by_white ? 1 : -1);
    for (int df : {-1, 1}) if (inside(tf + df, pawn_rank) && board[at(tf + df, pawn_rank)] == (by_white ? 'p' : 'P')) return true;
    constexpr int knight[8][2] = {{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
    for (const auto& d : knight) if (inside(tf + d[0], tr + d[1]) && board[at(tf + d[0], tr + d[1])] == (by_white ? 'n' : 'N')) return true;
    for (int df = -1; df <= 1; ++df) for (int dr = -1; dr <= 1; ++dr) {
        if (!df && !dr) continue;
        if (inside(tf + df, tr + dr) && board[at(tf + df, tr + dr)] == (by_white ? 'k' : 'K')) return true;
    }
    constexpr int rays[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
    for (int i = 0; i < 8; ++i) {
        int f = tf + rays[i][0], r = tr + rays[i][1], distance = 1;
        while (inside(f, r)) {
            char p = board[at(f, r)];
            if (p) {
                if (side(p, by_white)) {
                    char k = kind(p);
                    if (k == 'q' || (i < 4 && k == 'r') || (i >= 4 && k == 'b') || (distance == 1 && k == 'k')) return true;
                }
                break;
            }
            f += rays[i][0]; r += rays[i][1]; ++distance;
        }
    }
    return false;
}

bool check(bool white) {
    int king = -1;
    for (int i = 0; i < 64; ++i) if (board[i] == (white ? 'k' : 'K')) king = i;
    return king < 0 || attacked(king, !white);
}

std::vector<chess_move> legal_moves(bool white) {
    std::vector<chess_move> result;
    constexpr int knight[8][2] = {{1,2},{2,1},{2,-1},{1,-2},{-1,-2},{-2,-1},{-2,1},{-1,2}};
    constexpr int rays[8][2] = {{1,0},{-1,0},{0,1},{0,-1},{1,1},{1,-1},{-1,1},{-1,-1}};
    for (int from = 0; from < 64; ++from) {
        char p = board[from];
        if (!side(p, white)) continue;
        int f = file_of(from), r = rank_of(from);
        char k = kind(p);
        std::vector<int> targets;
        if (k == 'p') {
            int dir = white ? -1 : 1;
            if (inside(f, r + dir) && !board[at(f, r + dir)]) {
                targets.push_back(at(f, r + dir));
                int start = white ? 6 : 1;
                if (r == start && !board[at(f, r + dir * 2)]) targets.push_back(at(f, r + dir * 2));
            }
            for (int df : {-1, 1}) if (inside(f + df, r + dir) && board[at(f + df, r + dir)] && side(board[at(f + df, r + dir)], !white)) targets.push_back(at(f + df, r + dir));
        } else if (k == 'n') {
            for (const auto& d : knight) if (inside(f + d[0], r + d[1])) {
                int to = at(f + d[0], r + d[1]);
                if (!board[to] || side(board[to], !white)) targets.push_back(to);
            }
        } else if (k == 'k') {
            for (int df = -1; df <= 1; ++df) for (int dr = -1; dr <= 1; ++dr) if ((df || dr) && inside(f + df, r + dr)) {
                int to = at(f + df, r + dr);
                if (!board[to] || side(board[to], !white)) targets.push_back(to);
            }
        } else {
            for (int d = 0; d < 8; ++d) {
                if (k == 'b' && d < 4) continue;
                if (k == 'r' && d >= 4) continue;
                int nf = f + rays[d][0], nr = r + rays[d][1];
                while (inside(nf, nr)) {
                    int to = at(nf, nr);
                    if (!board[to]) targets.push_back(to);
                    else {
                        if (side(board[to], !white)) targets.push_back(to);
                        break;
                    }
                    nf += rays[d][0]; nr += rays[d][1];
                }
            }
        }
        for (int to : targets) {
            char captured = board[to];
            board[to] = p;
            board[from] = 0;
            if (k == 'p' && (rank_of(to) == 0 || rank_of(to) == 7)) board[to] = white ? 'q' : 'Q';
            bool safe = !check(white);
            board[from] = p;
            board[to] = captured;
            if (safe) result.push_back({from, to});
        }
    }
    return result;
}

void update_status() {
    auto moves = legal_moves(white_turn);
    if (moves.empty()) {
        finished = true;
        status = check(white_turn) ? (white_turn ? "checkmate - black wins" : "checkmate - white wins") : "draw - stalemate";
    } else {
        finished = false;
        status = white_turn ? "white to move" : "black to move";
        if (check(white_turn)) status += " - check";
    }
}

void draw_text_block(int x, int y, const std::string& value, int size) {
    if (!font) return;
    TTF_SetFontSize(font, size);
    SDL_Color color{245, 245, 240, 255};
    SDL_Surface* surface = TTF_RenderUTF8_Blended(font, value.c_str(), color);
    if (!surface) return;
    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    if (texture) {
        SDL_Rect destination{x, y, surface->w, surface->h};
        SDL_RenderCopy(renderer, texture, nullptr, &destination);
        SDL_DestroyTexture(texture);
    }
    SDL_FreeSurface(surface);
}
void paint() {
    SDL_SetRenderDrawColor(renderer, 28, 31, 35, 255);
    SDL_RenderClear(renderer);
    SDL_SetRenderDrawColor(renderer, 245, 245, 240, 255);
    draw_text_block(28, 20, "chess for linux", 26);
    SDL_SetRenderDrawColor(renderer, 190, 205, 194, 255);
    draw_text_block(28, 58, status, 16);
    draw_text_block(620, 24, "new game", 16);
    for (int r = 0; r < 8; ++r) for (int f = 0; f < 8; ++f) {
        int s = at(f, r);
        SDL_Color color = (f + r) % 2 == 0 ? SDL_Color{232,224,202,255} : SDL_Color{105,139,112,255};
        if (s == selected) color = {211,176,86,255};
        for (const auto& m : choices) if (m.to == s) color = board[s] ? SDL_Color{183,105,94,255} : SDL_Color{165,190,133,255};
        SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
        SDL_Rect square{origin_x + f * tile, origin_y + r * tile, tile, tile};
        SDL_RenderFillRect(renderer, &square);
        if (board[s]) {
            SDL_SetRenderDrawColor(renderer, white_piece(board[s]) ? 250 : 28, white_piece(board[s]) ? 250 : 30, white_piece(board[s]) ? 244 : 32, 255);
            SDL_Rect piece{square.x + 23, square.y + 18, 42, 52};
            SDL_RenderFillRect(renderer, &piece);
            SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, 255);
            SDL_Rect center{piece.x + 8, piece.y + 8, 26, 36};
            SDL_RenderFillRect(renderer, &center);
            SDL_SetRenderDrawColor(renderer, 30, 35, 32, 255);
            draw_text_block(square.x + 37, square.y + 32, std::string(1, static_cast<char>(std::toupper(static_cast<unsigned char>(board[s])))), 24);
        }
    }
    SDL_SetRenderDrawColor(renderer, 185, 195, 188, 255);
    draw_text_block(28, 814, "click a piece then a highlighted square", 16);
    SDL_RenderPresent(renderer);
}

void click_board(int x, int y) {
    int f = (x - origin_x) / tile, r = (y - origin_y) / tile;
    if (!inside(f, r) || x < origin_x || y < origin_y) return;
    int square = at(f, r);
    for (const auto& m : choices) if (m.to == square) {
        char p = board[m.from];
        board[m.to] = p;
        board[m.from] = 0;
        if (kind(p) == 'p' && (rank_of(m.to) == 0 || rank_of(m.to) == 7)) board[m.to] = white_turn ? 'q' : 'Q';
        white_turn = !white_turn;
        selected = -1;
        choices.clear();
        update_status();
        paint();
        return;
    }
    if (!finished && side(board[square], white_turn)) {
        selected = square;
        choices.clear();
        for (const auto& m : legal_moves(white_turn)) if (m.from == square) choices.push_back(m);
    } else {
        selected = -1;
        choices.clear();
    }
    paint();
}
}

int main(int argc, char** argv) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) return 1;
    if (TTF_Init() != 0) { SDL_Quit(); return 1; }
    font = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 20);
    if (!font) { TTF_Quit(); SDL_Quit(); return 1; }
    window = SDL_CreateWindow("chess for linux", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 760, 860, SDL_WINDOW_SHOWN);
    if (!window) { TTF_CloseFont(font); TTF_Quit(); SDL_Quit(); return 1; }
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) { SDL_DestroyWindow(window); TTF_CloseFont(font); TTF_Quit(); SDL_Quit(); return 1; }
    reset();
    update_status();
    paint();
    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_WaitEvent(&event)) {
            if (event.type == SDL_QUIT) { running = false; break; }
            if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                int x = event.button.x, y = event.button.y;
                if (x >= 620 && y < 55) { reset(); update_status(); paint(); }
                else click_board(x, y);
            }
            if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE) running = false;
            if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_EXPOSED) paint();
        }
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    TTF_CloseFont(font);
    TTF_Quit();
    SDL_Quit();
    return 0;
}
