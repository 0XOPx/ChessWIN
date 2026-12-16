#include <windows.h>
#include <windowsx.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

namespace {
constexpr int board_size = 8;
constexpr int square_size = 88;
constexpr int board_left = 60;
constexpr int board_top = 142;
constexpr int window_width = 1280;
constexpr int window_height = 930;
constexpr int sidebar_left = 820;

using board_type = std::array<char, 64>;

struct move {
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
    int half_moves = 0;
};

game_state game;
int selected_square = -1;
std::vector<move> selected_moves;
std::wstring status_text = L"your move";
bool versus_computer = true;
bool game_over = false;
HWND main_window = nullptr;

bool is_white(char piece) {
    return piece >= 'a' && piece <= 'z';
}

bool is_black(char piece) {
    return piece >= 'A' && piece <= 'Z';
}

bool is_side(char piece, bool white) {
    return white ? is_white(piece) : is_black(piece);
}

char piece_kind(char piece) {
    return static_cast<char>(piece >= 'A' && piece <= 'Z' ? piece - 'A' + 'a' : piece);
}

int file_of(int square) {
    return square % 8;
}

int rank_of(int square) {
    return square / 8;
}

bool inside(int file, int rank) {
    return file >= 0 && file < 8 && rank >= 0 && rank < 8;
}

int square_at(int file, int rank) {
    return rank * 8 + file;
}

game_state initial_state() {
    game_state state;
    const char* rows[8] = {
        "RNBQKBNR",
        "PPPPPPPP",
        "........",
        "........",
        "........",
        "........",
        "pppppppp",
        "rnbqkbnr"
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
    for (int i = 0; i < 64; ++i) {
        if (state.board[i] == king) return i;
    }
    return -1;
}

bool square_attacked(const game_state& state, int target, bool by_white) {
    int tf = file_of(target);
    int tr = rank_of(target);
    int pawn_rank = tr + (by_white ? 1 : -1);
    for (int df : {-1, 1}) {
        int f = tf + df;
        if (inside(f, pawn_rank)) {
            char p = state.board[square_at(f, pawn_rank)];
            if (p == (by_white ? 'p' : 'P')) return true;
        }
    }

    constexpr int knight_offsets[8][2] = {
        {1, 2}, {2, 1}, {2, -1}, {1, -2},
        {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}
    };
    for (const auto& offset : knight_offsets) {
        int f = tf + offset[0];
        int r = tr + offset[1];
        if (inside(f, r)) {
            char p = state.board[square_at(f, r)];
            if (p == (by_white ? 'n' : 'N')) return true;
        }
    }

    for (int df = -1; df <= 1; ++df) {
        for (int dr = -1; dr <= 1; ++dr) {
            if (df == 0 && dr == 0) continue;
            int f = tf + df;
            int r = tr + dr;
            if (inside(f, r)) {
                char p = state.board[square_at(f, r)];
                if (p == (by_white ? 'k' : 'K')) return true;
            }
        }
    }

    constexpr int directions[8][2] = {
        {1, 0}, {-1, 0}, {0, 1}, {0, -1},
        {1, 1}, {1, -1}, {-1, 1}, {-1, -1}
    };
    for (int d = 0; d < 8; ++d) {
        int f = tf + directions[d][0];
        int r = tr + directions[d][1];
        int distance = 1;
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

void apply_move(game_state& state, const move& m) {
    char piece = state.board[m.from];
    char captured = state.board[m.to];
    int from_file = file_of(m.from);
    int to_file = file_of(m.to);
    int from_rank = rank_of(m.from);
    int to_rank = rank_of(m.to);

    if (piece_kind(piece) == 'k') {
        if (is_white(piece)) {
            state.white_king_side = false;
            state.white_queen_side = false;
        } else {
            state.black_king_side = false;
            state.black_queen_side = false;
        }
        if (m.castle) {
            if (to_file == 6) {
                int rook_from = square_at(7, from_rank);
                int rook_to = square_at(5, from_rank);
                state.board[rook_to] = state.board[rook_from];
                state.board[rook_from] = 0;
            } else {
                int rook_from = square_at(0, from_rank);
                int rook_to = square_at(3, from_rank);
                state.board[rook_to] = state.board[rook_from];
                state.board[rook_from] = 0;
            }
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
    if (m.en_passant) {
        int captured_square = square_at(to_file, from_rank);
        state.board[captured_square] = 0;
    }
    state.board[m.to] = m.promotion ? (is_white(piece) ? m.promotion : static_cast<char>(m.promotion - 'a' + 'A')) : piece;

    state.en_passant_square = -1;
    if (piece_kind(piece) == 'p' && std::abs(to_rank - from_rank) == 2) {
        state.en_passant_square = square_at(from_file, (from_rank + to_rank) / 2);
    }

    state.half_moves = piece_kind(piece) == 'p' || captured != 0 ? 0 : state.half_moves + 1;
    state.white_to_move = !state.white_to_move;
}

std::vector<move> pseudo_moves(const game_state& state, bool white) {
    std::vector<move> moves;
    auto add = [&](int from, int to, bool ep = false, bool castle = false) {
        moves.push_back(move{from, to, 0, ep, castle});
    };

    for (int from = 0; from < 64; ++from) {
        char piece = state.board[from];
        if (!is_side(piece, white)) continue;
        int f = file_of(from);
        int r = rank_of(from);
        char kind = piece_kind(piece);

        if (kind == 'p') {
            int direction = white ? -1 : 1;
            int start_rank = white ? 6 : 1;
            int promotion_rank = white ? 0 : 7;
            int next_rank = r + direction;
            if (inside(f, next_rank) && state.board[square_at(f, next_rank)] == 0) {
                int to = square_at(f, next_rank);
                if (next_rank == promotion_rank) {
                    for (char promotion : {'q', 'r', 'b', 'n'}) moves.push_back(move{from, to, promotion, false, false});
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
                        for (char promotion : {'q', 'r', 'b', 'n'}) moves.push_back(move{from, to, promotion, false, false});
                    } else {
                        add(from, to);
                    }
                } else if (to == state.en_passant_square) {
                    add(from, to, true);
                }
            }
        } else if (kind == 'n') {
            constexpr int offsets[8][2] = {
                {1, 2}, {2, 1}, {2, -1}, {1, -2},
                {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}
            };
            for (const auto& offset : offsets) {
                int nf = f + offset[0];
                int nr = r + offset[1];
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
                int nf = f + directions[d][0];
                int nr = r + directions[d][1];
                while (inside(nf, nr)) {
                    int to = square_at(nf, nr);
                    char target = state.board[to];
                    if (target == 0) {
                        add(from, to);
                    } else {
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
                    int nf = f + df;
                    int nr = r + dr;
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
                    !square_attacked(state, square_at(6, home_rank), !white)) {
                    add(from, square_at(6, home_rank), false, true);
                }
                if (queen_side && state.board[square_at(1, home_rank)] == 0 &&
                    state.board[square_at(2, home_rank)] == 0 &&
                    state.board[square_at(3, home_rank)] == 0 &&
                    state.board[square_at(0, home_rank)] == rook &&
                    !square_attacked(state, square_at(3, home_rank), !white) &&
                    !square_attacked(state, square_at(2, home_rank), !white)) {
                    add(from, square_at(2, home_rank), false, true);
                }
            }
        }
    }
    return moves;
}

std::vector<move> legal_moves(const game_state& state, bool white) {
    std::vector<move> result;
    for (const move& m : pseudo_moves(state, white)) {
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
        if (piece == 0) continue;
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
    std::vector<move> moves = legal_moves(state, state.white_to_move);
    if (moves.empty()) {
        if (in_check(state, state.white_to_move)) return state.white_to_move ? -30000 - depth : 30000 + depth;
        return 0;
    }
    std::sort(moves.begin(), moves.end(), [&](const move& a, const move& b) {
        return piece_value(state.board[a.to]) > piece_value(state.board[b.to]);
    });
    if (state.white_to_move) {
        int best = std::numeric_limits<int>::min();
        for (const move& m : moves) {
            game_state next = state;
            apply_move(next, m);
            best = std::max(best, minimax(next, depth - 1, alpha, beta));
            alpha = std::max(alpha, best);
            if (beta <= alpha) break;
        }
        return best;
    }
    int best = std::numeric_limits<int>::max();
    for (const move& m : moves) {
        game_state next = state;
        apply_move(next, m);
        best = std::min(best, minimax(next, depth - 1, alpha, beta));
        beta = std::min(beta, best);
        if (beta <= alpha) break;
    }
    return best;
}

move computer_move(const game_state& state) {
    std::vector<move> moves = legal_moves(state, false);
    move best_move = moves.front();
    int best_score = std::numeric_limits<int>::max();
    for (const move& m : moves) {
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
    std::vector<move> moves = legal_moves(game, game.white_to_move);
    if (moves.empty()) {
        game_over = true;
        if (in_check(game, game.white_to_move)) {
            status_text = game.white_to_move ? L"checkmate - black wins" : L"checkmate - white wins";
        } else {
            status_text = L"draw - stalemate";
        }
        return;
    }
    game_over = false;
    bool checked = in_check(game, game.white_to_move);
    if (versus_computer) {
        status_text = game.white_to_move ? L"your move" : L"computer is thinking";
    } else {
        status_text = game.white_to_move ? L"white to move" : L"black to move";
    }
    if (checked) status_text += L" - check";
}

void refresh_game() {
    selected_square = -1;
    selected_moves.clear();
    update_status();
    InvalidateRect(main_window, nullptr, TRUE);
}

void run_computer_turn() {
    if (!versus_computer || game.white_to_move || game_over) return;
    status_text = L"computer is thinking";
    InvalidateRect(main_window, nullptr, TRUE);
    UpdateWindow(main_window);
    move m = computer_move(game);
    apply_move(game, m);
    update_status();
    InvalidateRect(main_window, nullptr, TRUE);
}

void start_new_game() {
    game = initial_state();
    refresh_game();
}

void draw_text(HDC dc, const std::wstring& text, int x, int y, COLORREF color, int size, bool bold = false) {
    HFONT font = CreateFontW(size, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HFONT old_font = static_cast<HFONT>(SelectObject(dc, font));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    TextOutW(dc, x, y, text.c_str(), static_cast<int>(text.size()));
    SelectObject(dc, old_font);
    DeleteObject(font);
}

void fill_rect(HDC dc, int left, int top, int right, int bottom, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    RECT rect{left, top, right, bottom};
    FillRect(dc, &rect, brush);
    DeleteObject(brush);
}

void draw_rounded_rect(HDC dc, int left, int top, int right, int bottom, int radius, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    RoundRect(dc, left, top, right, bottom, radius, radius);
    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);
    DeleteObject(brush);
    DeleteObject(pen);
}

void draw_centered_text(HDC dc, const std::wstring& text, int left, int top, int right, int bottom, COLORREF color, int size, bool bold = false) {
    HFONT font = CreateFontW(size, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    HFONT old_font = static_cast<HFONT>(SelectObject(dc, font));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    RECT rect{left, top, right, bottom};
    DrawTextW(dc, text.c_str(), static_cast<int>(text.size()), &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, old_font);
    DeleteObject(font);
}

void draw_button(HDC dc, int left, int top, int right, int bottom, const std::wstring& label, bool primary = false) {
    draw_rounded_rect(dc, left, top + 3, right, bottom + 3, 18, RGB(10, 14, 19));
    draw_rounded_rect(dc, left, top, right, bottom, 18, primary ? RGB(91, 145, 112) : RGB(43, 53, 65));
    draw_centered_text(dc, label, left + 8, top, right - 8, bottom, RGB(245, 248, 246), 16, true);
}

void draw_circle(HDC dc, int center_x, int center_y, int radius, COLORREF color) {
    HBRUSH brush = CreateSolidBrush(color);
    HPEN pen = CreatePen(PS_SOLID, 1, color);
    HGDIOBJ old_brush = SelectObject(dc, brush);
    HGDIOBJ old_pen = SelectObject(dc, pen);
    Ellipse(dc, center_x - radius, center_y - radius, center_x + radius, center_y + radius);
    SelectObject(dc, old_brush);
    SelectObject(dc, old_pen);
    DeleteObject(brush);
    DeleteObject(pen);
}

void draw_piece_glyph(HDC dc, wchar_t symbol, const RECT& rect, bool white) {
    HFONT font = CreateFontW(74, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Symbol");
    HFONT old_font = static_cast<HFONT>(SelectObject(dc, font));
    SetBkMode(dc, TRANSPARENT);
    RECT outline = rect;
    SetTextColor(dc, white ? RGB(83, 55, 37) : RGB(239, 218, 188));
    for (int dy = -2; dy <= 2; ++dy) {
        for (int dx = -2; dx <= 2; ++dx) {
            if (dx == 0 && dy == 0) continue;
            RECT edge = outline;
            OffsetRect(&edge, dx, dy);
            DrawTextW(dc, &symbol, 1, &edge, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }
    SetTextColor(dc, white ? RGB(255, 253, 246) : RGB(55, 51, 47));
    DrawTextW(dc, &symbol, 1, &rect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, old_font);
    DeleteObject(font);
}

void paint_board(HDC dc) {
    const COLORREF background = RGB(246, 241, 232);
    const COLORREF panel = RGB(255, 250, 241);
    const COLORREF muted = RGB(143, 111, 84);
    const COLORREF bright = RGB(57, 43, 32);
    const COLORREF light_square = RGB(240, 217, 181);
    const COLORREF dark_square = RGB(181, 136, 99);
    fill_rect(dc, 0, 0, window_width, window_height, background);

    draw_rounded_rect(dc, 32, 24, window_width - 32, 104, 22, panel);
    draw_text(dc, L"chesswin", 58, 39, bright, 29, true);
    draw_text(dc, L"CLASSIC CHESS", 60, 75, muted, 11, true);
    draw_text(dc, L"A timeless game, beautifully played", 860, 54, muted, 14);

    draw_rounded_rect(dc, 38, 120, 786, 870, 20, RGB(111, 73, 48));
    draw_rounded_rect(dc, 44, 126, 780, 864, 14, RGB(218, 184, 145));

    for (int rank = 0; rank < 8; ++rank) {
        for (int file = 0; file < 8; ++file) {
            int square = square_at(file, rank);
            int x = board_left + file * square_size;
            int y = board_top + rank * square_size;
            bool light = (file + rank) % 2 == 0;
            COLORREF color = light ? light_square : dark_square;
            if (square == selected_square) color = RGB(226, 183, 103);

            bool legal_target = false;
            bool capture_target = false;
            for (const move& m : selected_moves) {
                if (m.to == square) {
                    legal_target = true;
                    capture_target = game.board[square] != 0;
                }
            }

            fill_rect(dc, x, y, x + square_size, y + square_size, color);

            if (legal_target && !capture_target) {
                draw_circle(dc, x + square_size / 2, y + square_size / 2, 10, RGB(105, 72, 48));
            }

            if (capture_target) {
                HPEN pen = CreatePen(PS_SOLID, 5, RGB(143, 71, 52));
                HGDIOBJ old_pen = SelectObject(dc, pen);
                HGDIOBJ old_brush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
                Ellipse(dc, x + 7, y + 7, x + square_size - 7, y + square_size - 7);
                SelectObject(dc, old_brush);
                SelectObject(dc, old_pen);
                DeleteObject(pen);
            }

            char piece = game.board[square];
            if (piece != 0) {
                wchar_t symbol = L' ';
                switch (piece_kind(piece)) {
                    case 'k': symbol = is_white(piece) ? L'♔' : L'♚'; break;
                    case 'q': symbol = is_white(piece) ? L'♕' : L'♛'; break;
                    case 'r': symbol = is_white(piece) ? L'♖' : L'♜'; break;
                    case 'b': symbol = is_white(piece) ? L'♗' : L'♝'; break;
                    case 'n': symbol = is_white(piece) ? L'♘' : L'♞'; break;
                    case 'p': symbol = is_white(piece) ? L'♙' : L'♟'; break;
                }
                RECT piece_rect{x + 2, y - 2, x + square_size - 2, y + square_size - 2};
                draw_piece_glyph(dc, symbol, piece_rect, is_white(piece));
            }

            COLORREF coordinate_color = light ? RGB(139, 102, 72) : RGB(248, 226, 197);
            if (rank == 7) {
                std::wstring file_label(1, static_cast<wchar_t>(L'a' + file));
                draw_text(dc, file_label, x + square_size - 17, y + square_size - 19, coordinate_color, 13, true);
            }
            if (file == 0) {
                std::wstring rank_label(1, static_cast<wchar_t>(L'8' - rank));
                draw_text(dc, rank_label, x + 7, y + 5, coordinate_color, 13, true);
            }
        }
    }

    draw_rounded_rect(dc, sidebar_left, 126, 1248, 864, 20, panel);
    draw_text(dc, L"PLAY", sidebar_left + 30, 158, muted, 12, true);
    draw_text(dc, L"White", sidebar_left + 30, 207, bright, 25, true);
    draw_text(dc, versus_computer ? L"You" : L"Player 1", sidebar_left + 30, 242, muted, 15);

    draw_rounded_rect(dc, sidebar_left + 22, 292, 1226, 382, 14, RGB(245, 235, 219));
    draw_text(dc, game_over ? L"GAME FINISHED" : (game.white_to_move ? L"WHITE TO MOVE" : (versus_computer ? L"COMPUTER TURN" : L"BLACK TO MOVE")),
        sidebar_left + 42, 309, game_over ? RGB(150, 91, 56) : RGB(115, 83, 54), 12, true);
    draw_text(dc, status_text, sidebar_left + 42, 340, bright, 17, true);

    draw_text(dc, L"Black", sidebar_left + 30, 425, bright, 25, true);
    draw_text(dc, versus_computer ? L"Computer" : L"Player 2", sidebar_left + 30, 460, muted, 15);

    draw_text(dc, L"HOW TO PLAY", sidebar_left + 30, 532, muted, 12, true);
    draw_text(dc, L"Select one of your pieces.", sidebar_left + 30, 565, bright, 14);
    draw_text(dc, L"Choose a highlighted square.", sidebar_left + 30, 593, bright, 14);
    draw_text(dc, L"Legal moves are highlighted.", sidebar_left + 30, 621, muted, 13);

    draw_button(dc, sidebar_left + 22, 690, 1226, 750, L"New game", true);
    draw_button(dc, sidebar_left + 22, 772, 1226, 832, versus_computer ? L"Switch to 2 players" : L"Play vs computer");
    draw_text(dc, L"chesswin  -  v1.0.2", sidebar_left + 30, 842, muted, 11, true);
}
void handle_square_click(int x, int y) {
    int file = (x - board_left) / square_size;
    int rank = (y - board_top) / square_size;
    if (!inside(file, rank)) return;
    int square = square_at(file, rank);

    if (selected_square >= 0) {
        for (const move& m : selected_moves) {
            if (m.to == square) {
                apply_move(game, m);
                selected_square = -1;
                selected_moves.clear();
                update_status();
                InvalidateRect(main_window, nullptr, TRUE);
                run_computer_turn();
                return;
            }
        }
    }

    char piece = game.board[square];
    if (is_side(piece, game.white_to_move) && !(versus_computer && !game.white_to_move) && !game_over) {
        selected_square = square;
        selected_moves.clear();
        for (const move& m : legal_moves(game, game.white_to_move)) {
            if (m.from == square) selected_moves.push_back(m);
        }
    } else {
        selected_square = -1;
        selected_moves.clear();
    }
    InvalidateRect(main_window, nullptr, TRUE);
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam) {
    switch (message) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(window, &ps);
            paint_board(dc);
            EndPaint(window, &ps);
            return 0;
        }
        case WM_LBUTTONDOWN: {
            int x = GET_X_LPARAM(lparam);
            int y = GET_Y_LPARAM(lparam);
            if (x >= sidebar_left + 22 && x <= 1226 && y >= 690 && y <= 750) {
                start_new_game();
                return 0;
            }
            if (x >= sidebar_left + 22 && x <= 1226 && y >= 772 && y <= 832) {
                versus_computer = !versus_computer;
                start_new_game();
                return 0;
            }
            if (x >= board_left && x < board_left + 8 * square_size &&
                y >= board_top && y < board_top + 8 * square_size) {
                handle_square_click(x, y);
            }
            return 0;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(window, message, wparam, lparam);
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show_command) {
    game = initial_state();
    WNDCLASSEXW window_class{};
    window_class.cbSize = sizeof(window_class);
    window_class.style = CS_HREDRAW | CS_VREDRAW;
    window_class.lpfnWndProc = window_proc;
    window_class.hInstance = instance;
    window_class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    window_class.hbrBackground = CreateSolidBrush(RGB(246, 241, 232));
    window_class.lpszClassName = L"chess_for_windows";
    if (!RegisterClassExW(&window_class)) return 1;

    RECT rect{0, 0, window_width, window_height};
    AdjustWindowRect(&rect, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    main_window = CreateWindowExW(0, window_class.lpszClassName, L"chesswin",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
        nullptr, nullptr, instance, nullptr);
    if (!main_window) return 1;

    update_status();
    ShowWindow(main_window, show_command);
    UpdateWindow(main_window);

    MSG message{};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    return static_cast<int>(message.wParam);
}
