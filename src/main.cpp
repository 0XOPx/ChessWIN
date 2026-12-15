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
constexpr int square_size = 76;
constexpr int board_left = 24;
constexpr int board_top = 82;
constexpr int window_width = 760;
constexpr int window_height = 760;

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

void draw_button(HDC dc, int left, int top, int right, int bottom, const std::wstring& label) {
    fill_rect(dc, left, top, right, bottom, RGB(54, 91, 73));
    draw_text(dc, label, left + 14, top + 8, RGB(255, 255, 255), 17, true);
}

void paint_board(HDC dc) {
    fill_rect(dc, 0, 0, window_width, window_height, RGB(28, 31, 35));
    draw_text(dc, L"chess for windows", 24, 20, RGB(245, 245, 240), 25, true);
    draw_text(dc, status_text, 24, 52, RGB(192, 204, 194), 15);
    draw_button(dc, 644, 20, 740, 58, L"new game");
    draw_button(dc, 644, 64, 740, 102, versus_computer ? L"vs computer" : L"2 players");

    for (int rank = 0; rank < 8; ++rank) {
        for (int file = 0; file < 8; ++file) {
            int square = square_at(file, rank);
            int x = board_left + file * square_size;
            int y = board_top + rank * square_size;
            bool light = (file + rank) % 2 == 0;
            COLORREF color = light ? RGB(232, 224, 202) : RGB(105, 139, 112);
            if (square == selected_square) color = RGB(211, 176, 86);
            for (const move& m : selected_moves) {
                if (m.to == square) color = game.board[square] ? RGB(183, 105, 94) : RGB(165, 190, 133);
            }
            fill_rect(dc, x, y, x + square_size, y + square_size, color);
            char piece = game.board[square];
            if (piece != 0) {
                const wchar_t* symbols = L"";
                switch (piece_kind(piece)) {
                    case 'k': symbols = L"♚"; break;
                    case 'q': symbols = L"♛"; break;
                    case 'r': symbols = L"♜"; break;
                    case 'b': symbols = L"♝"; break;
                    case 'n': symbols = L"♞"; break;
                    case 'p': symbols = L"♟"; break;
                }
                COLORREF piece_color = is_white(piece) ? RGB(250, 250, 244) : RGB(28, 30, 32);
                HFONT font = CreateFontW(58, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                    SYMBOL_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                    DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI Symbol");
                HFONT old_font = static_cast<HFONT>(SelectObject(dc, font));
                SetBkMode(dc, TRANSPARENT);
                SetTextColor(dc, piece_color);
                TextOutW(dc, x + 13, y + 6, symbols, 1);
                SelectObject(dc, old_font);
                DeleteObject(font);
            }
            if (rank == 7) {
                std::wstring file_label(1, static_cast<wchar_t>(L'a' + file));
                draw_text(dc, file_label, x + square_size - 13, y + square_size - 19, light ? RGB(105, 139, 112) : RGB(232, 224, 202), 11, true);
            }
            if (file == 0) {
                std::wstring rank_label(1, static_cast<wchar_t>(L'8' - rank));
                draw_text(dc, rank_label, x + 4, y + 3, light ? RGB(105, 139, 112) : RGB(232, 224, 202), 11, true);
            }
        }
    }
    draw_text(dc, L"click a piece, then click a highlighted square", 24, 704, RGB(183, 190, 185), 14);
    draw_text(dc, L"white pieces move first", 24, 728, RGB(130, 143, 134), 12);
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
            if (x >= 644 && x <= 740 && y >= 20 && y <= 58) {
                start_new_game();
                return 0;
            }
            if (x >= 644 && x <= 740 && y >= 64 && y <= 102) {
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
    window_class.hbrBackground = CreateSolidBrush(RGB(28, 31, 35));
    window_class.lpszClassName = L"chess_for_windows";
    if (!RegisterClassExW(&window_class)) return 1;

    RECT rect{0, 0, window_width, window_height};
    AdjustWindowRect(&rect, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    main_window = CreateWindowExW(0, window_class.lpszClassName, L"chess for windows",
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
