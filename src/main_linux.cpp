#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace {
constexpr int board_size = 8;
constexpr int square_size = 72;
constexpr int board_left = 72;
constexpr int board_top = 150;
constexpr int window_width = 1080;
constexpr int window_height = 820;
constexpr int sidebar_left = 700;
using board_type = std::array<char, 64>;

struct chess_move {
    int from = -1;
    int to = -1;
    char promotion = 0;
    bool en_passant = false;
    bool castle = false;
};

struct game_state {
    board_type board{};
    bool white_to_move = true;
    bool white_king_side = true;
    bool white_queen_side = true;
    bool black_king_side = true;
    bool black_queen_side = true;
    int en_passant_square = -1;
};

game_state game;
int selected_square = -1;
std::vector<chess_move> selected_moves;
std::string status_text = "your move";
bool versus_computer = true;
bool game_over = false;
SDL_Window* window = nullptr;
SDL_Renderer* renderer = nullptr;
TTF_Font* font = nullptr;
TTF_Font* piece_font = nullptr;

bool is_white(char piece) { return piece >= 'a' && piece <= 'z'; }
bool is_black(char piece) { return piece >= 'A' && piece <= 'Z'; }
bool is_side(char piece, bool white) { return white ? is_white(piece) : is_black(piece); }
char piece_kind(char piece) { return static_cast<char>(piece >= 'A' && piece <= 'Z' ? piece - 'A' + 'a' : piece); }
int file_of(int square) { return square % 8; }
int rank_of(int square) { return square / 8; }
bool inside(int file, int rank) { return file >= 0 && file < 8 && rank >= 0 && rank < 8; }
int square_at(int file, int rank) { return rank * 8 + file; }

game_state initial_state() {
    game_state state;
    const char* rows[8] = {
        "RNBQKBNR", "PPPPPPPP", "........", "........",
        "........", "........", "pppppppp", "rnbqkbnr"
    };
    for (int rank = 0; rank < 8; ++rank) {
        for (int file = 0; file < 8; ++file) {
            char piece = rows[rank][file];
            state.board[square_at(file, rank)] = piece == '.' ? 0 : piece;
        }
    }
    return state;
}

int king_square(const game_state& state, bool white) {
    char king = white ? 'k' : 'K';
    for (int i = 0; i < 64; ++i) if (state.board[i] == king) return i;
    return -1;
}

bool square_attacked(const game_state& state, int target, bool by_white) {
    int tf = file_of(target);
    int tr = rank_of(target);
    int pawn_rank = tr + (by_white ? 1 : -1);
    for (int df : {-1, 1}) {
        int f = tf + df;
        if (inside(f, pawn_rank) && state.board[square_at(f, pawn_rank)] == (by_white ? 'p' : 'P')) return true;
    }
    constexpr int knight_offsets[8][2] = {
        {1, 2}, {2, 1}, {2, -1}, {1, -2},
        {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}
    };
    for (const auto& offset : knight_offsets) {
        int f = tf + offset[0], r = tr + offset[1];
        if (inside(f, r) && state.board[square_at(f, r)] == (by_white ? 'n' : 'N')) return true;
    }
    for (int df = -1; df <= 1; ++df) {
        for (int dr = -1; dr <= 1; ++dr) {
            if (df == 0 && dr == 0) continue;
            int f = tf + df, r = tr + dr;
            if (inside(f, r) && state.board[square_at(f, r)] == (by_white ? 'k' : 'K')) return true;
        }
    }
    constexpr int directions[8][2] = {
        {1, 0}, {-1, 0}, {0, 1}, {0, -1},
        {1, 1}, {1, -1}, {-1, 1}, {-1, -1}
    };
    for (int d = 0; d < 8; ++d) {
        int f = tf + directions[d][0], r = tr + directions[d][1], distance = 1;
        while (inside(f, r)) {
            char p = state.board[square_at(f, r)];
            if (p != 0) {
                if (is_side(p, by_white)) {
                    char kind = piece_kind(p);
                    bool diagonal = d >= 4;
                    if (kind == 'q' || (diagonal && kind == 'b') || (!diagonal && kind == 'r')) return true;
                    if (distance == 1 && kind == 'k') return true;
                }
                break;
            }
            f += directions[d][0];
            r += directions[d][1];
            ++distance;
        }
    }
    return false;
}

bool in_check(const game_state& state, bool white) {
    int king = king_square(state, white);
    return king < 0 || square_attacked(state, king, !white);
}

void apply_move(game_state& state, const chess_move& m) {
    char piece = state.board[m.from];
    char captured = state.board[m.to];
    int from_file = file_of(m.from), to_file = file_of(m.to);
    int from_rank = rank_of(m.from), to_rank = rank_of(m.to);
    if (piece_kind(piece) == 'k') {
        if (is_white(piece)) {
            state.white_king_side = false;
            state.white_queen_side = false;
        } else {
            state.black_king_side = false;
            state.black_queen_side = false;
        }
        if (m.castle) {
            int rook_from = square_at(to_file == 6 ? 7 : 0, from_rank);
            int rook_to = square_at(to_file == 6 ? 5 : 3, from_rank);
            state.board[rook_to] = state.board[rook_from];
            state.board[rook_from] = 0;
        }
    }
    if (piece_kind(piece) == 'r') {
        if (m.from == square_at(0, 0)) state.black_queen_side = false;
        if (m.from == square_at(7, 0)) state.black_king_side = false;
        if (m.from == square_at(0, 7)) state.white_queen_side = false;
        if (m.from == square_at(7, 7)) state.white_king_side = false;
    }
    if (captured == 'R' && m.to == square_at(0, 0)) state.black_queen_side = false;
    if (captured == 'R' && m.to == square_at(7, 0)) state.black_king_side = false;
    if (captured == 'r' && m.to == square_at(0, 7)) state.white_queen_side = false;
    if (captured == 'r' && m.to == square_at(7, 7)) state.white_king_side = false;
    state.board[m.from] = 0;
    if (m.en_passant) state.board[square_at(to_file, from_rank)] = 0;
    state.board[m.to] = m.promotion ? (is_white(piece) ? m.promotion : static_cast<char>(m.promotion - 'a' + 'A')) : piece;
    state.en_passant_square = -1;
    if (piece_kind(piece) == 'p' && std::abs(to_rank - from_rank) == 2) {
        state.en_passant_square = square_at(from_file, (from_rank + to_rank) / 2);
    }
    state.white_to_move = !state.white_to_move;
}

std::vector<chess_move> pseudo_moves(const game_state& state, bool white) {
    std::vector<chess_move> moves;
    auto add = [&](int from, int to, bool ep = false, bool castle = false) {
        moves.push_back(chess_move{from, to, 0, ep, castle});
    };
    for (int from = 0; from < 64; ++from) {
        char piece = state.board[from];
        if (!is_side(piece, white)) continue;
        int f = file_of(from), r = rank_of(from);
        char kind = piece_kind(piece);
        if (kind == 'p') {
            int direction = white ? -1 : 1;
            int start_rank = white ? 6 : 1;
            int promotion_rank = white ? 0 : 7;
            int next_rank = r + direction;
            if (inside(f, next_rank) && state.board[square_at(f, next_rank)] == 0) {
                int to = square_at(f, next_rank);
                if (next_rank == promotion_rank) {
                    for (char promotion : {'q', 'r', 'b', 'n'}) moves.push_back(chess_move{from, to, promotion, false, false});
                } else {
                    add(from, to);
                    int double_rank = r + direction * 2;
                    if (r == start_rank && state.board[square_at(f, double_rank)] == 0) add(from, square_at(f, double_rank));
                }
            }
            for (int df : {-1, 1}) {
                int nf = f + df;
                if (!inside(nf, next_rank)) continue;
                int to = square_at(nf, next_rank);
                char target = state.board[to];
                if (target != 0 && is_side(target, !white)) {
                    if (next_rank == promotion_rank) {
                        for (char promotion : {'q', 'r', 'b', 'n'}) moves.push_back(chess_move{from, to, promotion, false, false});
                    } else add(from, to);
                } else if (to == state.en_passant_square) add(from, to, true);
            }
        } else if (kind == 'n') {
            constexpr int offsets[8][2] = {
                {1, 2}, {2, 1}, {2, -1}, {1, -2},
                {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}
            };
            for (const auto& offset : offsets) {
                int nf = f + offset[0], nr = r + offset[1];
                if (!inside(nf, nr)) continue;
                char target = state.board[square_at(nf, nr)];
                if (target == 0 || is_side(target, !white)) add(from, square_at(nf, nr));
            }
        } else if (kind == 'b' || kind == 'r' || kind == 'q') {
            constexpr int directions[8][2] = {
                {1, 0}, {-1, 0}, {0, 1}, {0, -1},
                {1, 1}, {1, -1}, {-1, 1}, {-1, -1}
            };
            for (int d = 0; d < 8; ++d) {
                bool diagonal = d >= 4;
                if (kind == 'b' && !diagonal) continue;
                if (kind == 'r' && diagonal) continue;
                int nf = f + directions[d][0], nr = r + directions[d][1];
                while (inside(nf, nr)) {
                    int to = square_at(nf, nr);
                    char target = state.board[to];
                    if (target == 0) add(from, to);
                    else {
                        if (is_side(target, !white)) add(from, to);
                        break;
                    }
                    nf += directions[d][0];
                    nr += directions[d][1];
                }
            }
        } else if (kind == 'k') {
            for (int df = -1; df <= 1; ++df) {
                for (int dr = -1; dr <= 1; ++dr) {
                    if (df == 0 && dr == 0) continue;
                    int nf = f + df, nr = r + dr;
                    if (!inside(nf, nr)) continue;
                    char target = state.board[square_at(nf, nr)];
                    if (target == 0 || is_side(target, !white)) add(from, square_at(nf, nr));
                }
            }
            int home_rank = white ? 7 : 0;
            bool king_side = white ? state.white_king_side : state.black_king_side;
            bool queen_side = white ? state.white_queen_side : state.black_queen_side;
            char rook = white ? 'r' : 'R';
            if (r == home_rank && f == 4 && !in_check(state, white)) {
                if (king_side && state.board[square_at(5, home_rank)] == 0 &&
                    state.board[square_at(6, home_rank)] == 0 &&
                    state.board[square_at(7, home_rank)] == rook &&
                    !square_attacked(state, square_at(5, home_rank), !white) &&
                    !square_attacked(state, square_at(6, home_rank), !white)) add(from, square_at(6, home_rank), false, true);
                if (queen_side && state.board[square_at(1, home_rank)] == 0 &&
                    state.board[square_at(2, home_rank)] == 0 &&
                    state.board[square_at(3, home_rank)] == 0 &&
                    state.board[square_at(0, home_rank)] == rook &&
                    !square_attacked(state, square_at(3, home_rank), !white) &&
                    !square_attacked(state, square_at(2, home_rank), !white)) add(from, square_at(2, home_rank), false, true);
            }
        }
    }
    return moves;
}

std::vector<chess_move> legal_moves(const game_state& state, bool white) {
    std::vector<chess_move> result;
    for (const chess_move& m : pseudo_moves(state, white)) {
        game_state next = state;
        apply_move(next, m);
        if (!in_check(next, white)) result.push_back(m);
    }
    return result;
}

int piece_value(char piece) {
    switch (piece_kind(piece)) {
        case 'p': return 100;
        case 'n': return 320;
        case 'b': return 335;
        case 'r': return 500;
        case 'q': return 900;
        case 'k': return 20000;
        default: return 0;
    }
}

int evaluate(const game_state& state) {
    int score = 0;
    for (int i = 0; i < 64; ++i) {
        char piece = state.board[i];
        if (!piece) continue;
        int value = piece_value(piece);
        int advance = is_white(piece) ? 6 - rank_of(i) : rank_of(i) - 1;
        if (piece_kind(piece) == 'p') value += advance * 7;
        if (piece_kind(piece) == 'n' || piece_kind(piece) == 'b') {
            int center_distance = std::abs(file_of(i) * 2 - 7) + std::abs(rank_of(i) * 2 - 7);
            value += 28 - center_distance * 3;
        }
        score += is_white(piece) ? value : -value;
    }
    return score;
}

int minimax(const game_state& state, int depth, int alpha, int beta) {
    if (depth == 0) return evaluate(state);
    std::vector<chess_move> moves = legal_moves(state, state.white_to_move);
    if (moves.empty()) {
        if (in_check(state, state.white_to_move)) return state.white_to_move ? -30000 - depth : 30000 + depth;
        return 0;
    }
    std::sort(moves.begin(), moves.end(), [&](const chess_move& a, const chess_move& b) {
        return piece_value(state.board[a.to]) > piece_value(state.board[b.to]);
    });
    if (state.white_to_move) {
        int best = std::numeric_limits<int>::min();
        for (const chess_move& m : moves) {
            game_state next = state;
            apply_move(next, m);
            best = std::max(best, minimax(next, depth - 1, alpha, beta));
            alpha = std::max(alpha, best);
            if (beta <= alpha) break;
        }
        return best;
    }
    int best = std::numeric_limits<int>::max();
    for (const chess_move& m : moves) {
        game_state next = state;
        apply_move(next, m);
        best = std::min(best, minimax(next, depth - 1, alpha, beta));
        beta = std::min(beta, best);
        if (beta <= alpha) break;
    }
    return best;
}

chess_move computer_move(const game_state& state) {
    std::vector<chess_move> moves = legal_moves(state, false);
    chess_move best_move = moves.front();
    int best_score = std::numeric_limits<int>::max();
    for (const chess_move& m : moves) {
        game_state next = state;
        apply_move(next, m);
        int score = minimax(next, 2, std::numeric_limits<int>::min() + 1, std::numeric_limits<int>::max());
        if (score < best_score) {
            best_score = score;
            best_move = m;
        }
    }
    return best_move;
}

void update_status() {
    std::vector<chess_move> moves = legal_moves(game, game.white_to_move);
    if (moves.empty()) {
        game_over = true;
        status_text = in_check(game, game.white_to_move)
            ? (game.white_to_move ? "checkmate - black wins" : "checkmate - white wins")
            : "draw - stalemate";
        return;
    }
    game_over = false;
    status_text = versus_computer
        ? (game.white_to_move ? "your move" : "computer is thinking")
        : (game.white_to_move ? "white to move" : "black to move");
    if (in_check(game, game.white_to_move)) status_text += " - check";
}

void draw_text(const std::string& value, int x, int y, SDL_Color color, int size, bool bold = false) {
    if (!font) return;
    TTF_SetFontSize(font, size);
    TTF_SetFontStyle(font, bold ? TTF_STYLE_BOLD : TTF_STYLE_NORMAL);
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

void draw_piece_text(const std::string& value, int x, int y, SDL_Color color, int size) {
    if (!piece_font) return;
    TTF_SetFontSize(piece_font, size);
    TTF_SetFontStyle(piece_font, TTF_STYLE_NORMAL);
    SDL_Surface* surface = TTF_RenderUTF8_Blended(piece_font, value.c_str(), color);
    if (!surface) return;
    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    if (texture) {
        SDL_Rect destination{x, y, surface->w, surface->h};
        SDL_RenderCopy(renderer, texture, nullptr, &destination);
        SDL_DestroyTexture(texture);
    }
    SDL_FreeSurface(surface);
}

void fill_rect(int left, int top, int right, int bottom, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    SDL_Rect rect{left, top, right - left, bottom - top};
    SDL_RenderFillRect(renderer, &rect);
}

void rounded_rect(int left, int top, int right, int bottom, int radius, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    for (int y = top; y < bottom; ++y) {
        int inset = 0;
        if (y < top + radius) {
            int dy = top + radius - y;
            inset = radius - static_cast<int>(std::sqrt(radius * radius - dy * dy));
        } else if (y >= bottom - radius) {
            int dy = y - (bottom - radius - 1);
            inset = radius - static_cast<int>(std::sqrt(radius * radius - dy * dy));
        }
        SDL_RenderDrawLine(renderer, left + inset, y, right - inset - 1, y);
    }
}

void draw_button(int left, int top, int right, int bottom, const std::string& label, bool primary = false) {
    rounded_rect(left, top + 3, right, bottom + 3, 10, SDL_Color{9, 13, 18, 110});
    rounded_rect(left, top, right, bottom, 10, primary ? SDL_Color{91, 145, 112, 255} : SDL_Color{43, 53, 65, 255});
    int text_width = 0;
    int text_height = 0;
    TTF_SizeUTF8(font, label.c_str(), &text_width, &text_height);
    draw_text(label, left + (right - left - text_width) / 2, top + (bottom - top - text_height) / 2, SDL_Color{245, 248, 246, 255}, 16, true);
}

std::string piece_symbol(char piece) {
    switch (piece_kind(piece)) {
        case 'k': return is_white(piece) ? "♔" : "♚";
        case 'q': return is_white(piece) ? "♕" : "♛";
        case 'r': return is_white(piece) ? "♖" : "♜";
        case 'b': return is_white(piece) ? "♗" : "♝";
        case 'n': return is_white(piece) ? "♘" : "♞";
        case 'p': return is_white(piece) ? "♙" : "♟";
        default: return "";
    }
}

void draw_circle(int center_x, int center_y, int radius, SDL_Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, color.a);
    for (int y = -radius; y <= radius; ++y) {
        int half_width = static_cast<int>(std::sqrt(radius * radius - y * y));
        SDL_RenderDrawLine(renderer, center_x - half_width, center_y + y, center_x + half_width, center_y + y);
    }
}

void paint() {
    const SDL_Color background{18, 24, 31, 255};
    const SDL_Color panel{28, 37, 47, 255};
    const SDL_Color muted{151, 165, 176, 255};
    const SDL_Color bright{239, 244, 241, 255};
    fill_rect(0, 0, window_width, window_height, background);

    rounded_rect(32, 24, window_width - 32, 100, 16, panel);
    draw_text("CHESSWIN", 58, 42, bright, 27, true);
    draw_text("CLASSIC CHESS", 60, 73, muted, 11, true);
    draw_text("A simple game of strategy", 750, 54, muted, 14);

    rounded_rect(48, 126, 48 + square_size * 8 + 48, 126 + square_size * 8 + 48, 18, SDL_Color{10, 14, 19, 255});
    for (int rank = 0; rank < 8; ++rank) {
        for (int file = 0; file < 8; ++file) {
            int square = square_at(file, rank);
            int x = board_left + file * square_size;
            int y = board_top + rank * square_size;
            SDL_Color color = (file + rank) % 2 == 0
                ? SDL_Color{232, 230, 216, 255}
                : SDL_Color{105, 139, 119, 255};
            if (square == selected_square) color = SDL_Color{220, 184, 100, 255};
            bool legal_target = false;
            for (const chess_move& m : selected_moves) {
                if (m.to == square) {
                    legal_target = true;
                    if (game.board[square]) color = SDL_Color{190, 103, 91, 255};
                }
            }
            fill_rect(x, y, x + square_size, y + square_size, color);
            char piece = game.board[square];
            if (legal_target && !piece) {
                draw_circle(x + square_size / 2, y + square_size / 2, 9, SDL_Color{45, 70, 56, 115});
            }
            if (piece) {
                SDL_Color piece_color = is_white(piece)
                    ? SDL_Color{250, 250, 246, 255}
                    : SDL_Color{30, 36, 39, 255};
                int text_width = 0;
                int text_height = 0;
                std::string symbol = piece_symbol(piece);
                TTF_SetFontSize(piece_font, 53);
                TTF_SizeUTF8(piece_font, symbol.c_str(), &text_width, &text_height);
                draw_piece_text(symbol, x + (square_size - text_width) / 2, y + (square_size - text_height) / 2 - 3, piece_color, 53);
            }
            if (rank == 7) draw_text(std::string(1, static_cast<char>('a' + file)), x + square_size - 13, y + square_size - 17, (file + rank) % 2 == 0 ? SDL_Color{91, 99, 91, 255} : SDL_Color{224, 232, 223, 255}, 11, true);
            if (file == 0) draw_text(std::to_string(8 - rank), x + 5, y + 3, (file + rank) % 2 == 0 ? SDL_Color{91, 99, 91, 255} : SDL_Color{224, 232, 223, 255}, 11, true);
        }
    }

    rounded_rect(sidebar_left, 126, 1040, 764, 16, panel);
    draw_text("GAME", sidebar_left + 26, 152, muted, 12, true);
    draw_text("White", sidebar_left + 26, 194, bright, 22, true);
    draw_text(versus_computer ? "You" : "Player 1", sidebar_left + 26, 224, muted, 14);
    rounded_rect(sidebar_left + 22, 270, 1018, 334, 10, SDL_Color{37, 49, 60, 255});
    draw_text(game_over ? "GAME OVER" : (game.white_to_move ? "YOUR TURN" : (versus_computer ? "COMPUTER TURN" : "BLACK TO MOVE")), sidebar_left + 40, 284, game_over ? SDL_Color{229, 174, 115, 255} : SDL_Color{145, 204, 164, 255}, 12, true);
    draw_text(status_text, sidebar_left + 40, 309, bright, 16, true);
    draw_text("Black", sidebar_left + 26, 365, bright, 22, true);
    draw_text(versus_computer ? "Computer" : "Player 2", sidebar_left + 26, 395, muted, 14);

    draw_text("CONTROLS", sidebar_left + 26, 458, muted, 12, true);
    draw_text("Select a piece to see its legal moves.", sidebar_left + 26, 486, bright, 13);
    draw_text("Select a highlighted square to move.", sidebar_left + 26, 511, bright, 13);
    draw_text("Escape to quit.", sidebar_left + 26, 536, muted, 12);

    draw_button(sidebar_left + 22, 588, 1018, 640, "New game", true);
    draw_button(sidebar_left + 22, 654, 1018, 706, versus_computer ? "Switch to 2 players" : "Play vs computer");
    draw_text("CHESSWIN  •  v1.0.2", sidebar_left + 26, 735, muted, 11, true);
    SDL_RenderPresent(renderer);
}

void refresh_game() {
    selected_square = -1;
    selected_moves.clear();
    update_status();
    paint();
}

void run_computer_turn() {
    if (!versus_computer || game.white_to_move || game_over) return;
    status_text = "computer is thinking";
    paint();
    chess_move m = computer_move(game);
    apply_move(game, m);
    update_status();
    paint();
}

void start_new_game() {
    game = initial_state();
    refresh_game();
}

void handle_square_click(int x, int y) {
    if (x < board_left || x >= board_left + 8 * square_size ||
        y < board_top || y >= board_top + 8 * square_size) return;
    int file = (x - board_left) / square_size;
    int rank = (y - board_top) / square_size;
    int square = square_at(file, rank);
    for (const chess_move& m : selected_moves) {
        if (m.to == square) {
            apply_move(game, m);
            selected_square = -1;
            selected_moves.clear();
            update_status();
            paint();
            run_computer_turn();
            return;
        }
    }
    if (!game_over && !(versus_computer && !game.white_to_move) && is_side(game.board[square], game.white_to_move)) {
        selected_square = square;
        selected_moves.clear();
        for (const chess_move& m : legal_moves(game, game.white_to_move)) {
            if (m.from == square) selected_moves.push_back(m);
        }
    } else {
        selected_square = -1;
        selected_moves.clear();
    }
    paint();
}
}

int main(int argc, char** argv) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) return 1;
    if (TTF_Init() != 0) {
        SDL_Quit();
        return 1;
    }
    const char* font_paths[] = {
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans.ttf"
    };
    for (const char* path : font_paths) {
        font = TTF_OpenFont(path, 20);
        if (font) break;
    }
    const char* piece_font_paths[] = {
        "/usr/share/fonts/truetype/noto/NotoSansSymbols2-Regular.ttf",
        "/usr/share/fonts/truetype/noto/NotoSansSymbols-Regular.ttf"
    };
    for (const char* path : piece_font_paths) {
        piece_font = TTF_OpenFont(path, 53);
        if (piece_font) break;
    }
    if (!piece_font) piece_font = TTF_OpenFont("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", 53);
    if (!font || !piece_font) {
        if (font) TTF_CloseFont(font);
        if (piece_font) TTF_CloseFont(piece_font);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }
    window = SDL_CreateWindow("chess for linux", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        window_width, window_height, SDL_WINDOW_SHOWN);
    if (!window) {
        TTF_CloseFont(font);
        TTF_CloseFont(piece_font);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    if (!renderer) {
        SDL_DestroyWindow(window);
        TTF_CloseFont(font);
        TTF_CloseFont(piece_font);
        TTF_Quit();
        SDL_Quit();
        return 1;
    }
    game = initial_state();
    update_status();
    paint();
    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_WaitEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = false;
                break;
            }
            if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                int x = event.button.x;
                int y = event.button.y;
                if (x >= sidebar_left + 22 && x <= 1018 && y >= 588 && y <= 640) {
                    start_new_game();
                } else if (x >= sidebar_left + 22 && x <= 1018 && y >= 654 && y <= 706) {
                    versus_computer = !versus_computer;
                    start_new_game();
                } else {
                    handle_square_click(x, y);
                }
            }
            if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE) running = false;
            if (event.type == SDL_WINDOWEVENT && event.window.event == SDL_WINDOWEVENT_EXPOSED) paint();
        }
    }
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    TTF_CloseFont(font);
    TTF_CloseFont(piece_font);
    TTF_Quit();
    SDL_Quit();
    return 0;
}