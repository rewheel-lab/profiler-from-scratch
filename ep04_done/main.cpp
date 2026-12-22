#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <numbers>

#include "framework/canvas.h"
// 文字を描く道具（draw_text）。フォントレンダラー編 #02 で作ったものを、そのまま使う
// Text drawing tool (draw_text), reused from Font Renderer #02.
#include "text.h"  

// (x, y) のピクセルを color にする
// Set the pixel at (x, y) to color.
void set_pixel(Canvas& canvas, int x, int y, Color color) {
    // 画面の外は何もしない。はみ出して pixels の外を書くと、プログラムが壊れるため
    // Do nothing outside the screen. Writing past pixels would break the program.
    if (x < 0 || x >= canvas.width || y < 0 || y >= canvas.height) {
        return;
    }
    canvas.pixels[y * canvas.width + x] = color;
}

// ラスタライザー編 #02 で作った draw_line を、そのまま使う
// (x0, y0) から (x1, y1) まで、1ピクセルずつ進みながら線を引く
// Reuse draw_line from Rasterizer #02 as is.
// Draw a line from (x0, y0) to (x1, y1), stepping one pixel at a time.
void draw_line(Canvas& canvas, int x0, int y0, int x1, int y1, Color color) {
    const int dx = x1 - x0;
    const int dy = y1 - y0;

    // x と y のうち長いほうの軸で数える。短いほうは1歩で1マス以下しか動かないので、間が空かない
    // Count along the longer of the x and y axes. The shorter axis moves by at most one cell per step, so there are no gaps.
    const int steps = std::max(std::abs(dx), std::abs(dy));

    // 始点と終点が同じ場所だと steps が 0 になり、下の割り算ができない。点を1つ打って終わる
    // If the start and end are the same, steps is 0 and the division below is not possible. Draw one point and return.
    if (steps == 0) {
        set_pixel(canvas, x0, y0, color);
        return;
    }

    for (int i = 0; i <= steps; i++) {
        // t は 0（始点）から 1（終点）まで進む割合
        // t is the fraction along the line, from 0 (start) to 1 (end).
        const float t = static_cast<float>(i) / static_cast<float>(steps);

        // 切り捨て（static_cast<int> だけ）だと、いつも 0 の向きに削れて線が片側にずれる。最も近いピクセルに丸める
        // Truncating with static_cast<int> always rounds toward 0 and shifts the line to one side. Round to the nearest pixel.
        const int x = x0 + static_cast<int>(std::round(static_cast<float>(dx) * t));
        const int y = y0 + static_cast<int>(std::round(static_cast<float>(dy) * t));
        set_pixel(canvas, x, y, color);
    }
}

// 左上が (x, y)、幅 width、高さ height の四角を color で塗りつぶす。グラフの後ろを暗くするために用意してある
// Fill a rectangle with color, with its upper-left corner at (x, y), width, and height. This darkens the graph background.
void fill_rect(Canvas& canvas, int x, int y, int width, int height, Color color) {
    for (int dy = 0; dy < height; dy++) {
        for (int dx = 0; dx < width; dx++) {
            set_pixel(canvas, x + dx, y + dy, color);
        }
    }
}

// 画面に、点を count 個、あちこちに打つ。時間を測る相手にする、わざと重めの処理として用意してある
// 点の数を増やすほど、時間がかかる。この回の主役ではないので、中身は読まなくてよい
// 乱数の種を毎回同じにするので、点は毎フレーム同じ場所に打たれる（ちらつかない）
// Draw count points around the screen. This deliberately heavy operation is used to measure time.
// The more points there are, the longer it takes. This is not the focus of the episode, so you can skip its details.
// Use the same random seed each time so points stay in the same places every frame (no flicker).
void scatter_points(Canvas& canvas, int count) {
    std::srand(1);

    // 上の40ピクセルは、文字を出すために空けておく。点と文字が重なると読めないため
    // Leave the top 40 pixels empty for text. Points would overlap the text and make it hard to read.
    const int top = 40;
    const Color pale_blue = {160, 200, 255};

    for (int i = 0; i < count; i++) {
        const int x = std::rand() % canvas.width;
        const int y = top + std::rand() % (canvas.height - top);
        set_pixel(canvas, x, y, pale_blue);
    }
}

// 表の上のふちの y。この回で、画面の上に区間の帯と表を置く場所を空けてある（下のグラフも、そのぶん下に寄せてある）
// The y coordinate of the table's top edge. This episode leaves room at the top for the section bar and table, moving the graph below them.
const int table_y = 24;

// 平均・最大・最小の文字を置く場所。表の右隣
// Position of the average, maximum, and minimum text, to the right of the table.
const int stats_x = 188;
const int stats_width = 126;

// 1フレームに記録できる区間の数
// The number of sections that can be recorded in one frame.
const int max_sections = 32;

// 入れ子の深さの上限。ふつうは数段しか入れ子にしないので、余裕を見て 64 段
// Maximum nesting depth. Nesting is usually only a few levels deep, so allow up to 64.
const int max_depth = 64;

// 区間1つ分の記録
// The record for one section.
struct Section {
    // 区間の名前。"update" のような文字列リテラルを渡す。文字はコピーせず、置き場所だけを覚える
    // Section name. Pass a string literal such as "update". Keep only its address instead of copying the text.
    const char* name;
    // フレームの始まりから、この区間が始まるまでの時間（ミリ秒）
    // Time from the start of the frame until this section starts, in milliseconds.
    double start_ms;
    // フレームの始まりから、この区間が終わるまでの時間（ミリ秒）。まだ終わっていない区間は、start_ms と同じ（長さ 0）
    // Time from the start of the frame until this section ends, in milliseconds. If it has not ended yet, this is the same as start_ms (length 0).
    double end_ms;
    // 入れ子の深さ。いちばん外側の区間が 0、その中の区間が 1
    // Nesting depth. The outermost section is 0, and the section inside it is 1.
    int depth;
    // 表と帯で、この区間を表す色
    // The color used for this section in the table and bar.
    Color color;
};

// 1フレーム分の記録
// The record for one frame.
struct FrameProfile {
    // 区間の記録。始まった順に並ぶ
    // Section records, ordered by their start times.
    Section sections[max_sections];
    // 記録した区間の数
    // Number of recorded sections.
    int count;
    // いま開いている（始まって、まだ終わっていない）区間が、sections の何番かを、始まった順に積み重ねたもの
    // 皿を重ねるのと同じで、上に載せるのも、降ろすのも、いちばん上の1枚だけ
    // The open sections (started but not ended), stored by section index in the order they started.
    // Like stacking plates, only the top item can be added or removed.
    int open[max_depth];
    // 積み重ねの高さ。開いている区間の数であり、次に始まる区間の入れ子の深さでもある
    // Stack depth: the number of open sections and the nesting depth of the next section to start.
    int depth;
    // このフレームが始まった時刻。steady_clock::now() が返す値を入れる型で書く。区間の時刻は、ここからの経過時間で記録する
    // The time this frame started. Use the type returned by steady_clock::now(). Record section times as elapsed time from here.
    std::chrono::steady_clock::time_point frame_start;
};

// 記録先。1つだけ、ここに置く
// 引数で持ち回ると、区間を1つ足すたびに、関数の引数を全部書き換えることになる。どの関数の中からでも区間を足せるように、グローバル変数にする
// The one place where records are stored. Keep it here.
// Passing it as an argument would require changing every function's arguments each time a section is added. Make it global so any function can add a section.
FrameProfile profile = {};

// 区間に順番に配る色。区間が色の数より多いときは、先頭に戻って使い回す
// Assign colors to sections in order. If there are more sections than colors, wrap around and reuse the colors.
const int section_color_count = 8;
const Color section_colors[section_color_count] = {
    {255, 160, 60},
    {90, 150, 255},
    {255, 90, 90},
    {255, 130, 200},
    {110, 220, 110},
    {250, 225, 70},
    {190, 120, 255},
    {70, 215, 225},
};

// 新しいフレームの記録を始める。前のフレームの区間を消して、時計を合わせる
// Start recording a new frame. Clear the previous frame's sections and reset the clock.
void start_frame() {
    profile.count = 0;
    profile.frame_start = std::chrono::steady_clock::now();
}

// フレームが始まってから、いままでの時間（ミリ秒）
// Time since the frame started, in milliseconds.
double elapsed_ms() {
    const std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - profile.frame_start;
    return elapsed.count();
}

// 区間を始める。名前と始まった時刻を記録して、開いている区間の積み重ねの上に載せる
// 直接呼ぶ代わりに、下の ScopedSection を使う
// Start a section. Record its name and start time, then push it onto the open-section stack.
// Use ScopedSection below instead of calling this directly.
void begin_section(const char* name) {
    // 記録できる数を超えたら、記録しない（番号は -1）。範囲の外に書くと、プログラムが壊れるため
    // If the record limit is exceeded, skip recording and return -1. Writing out of bounds would break the program.
    int index = -1;
    if (profile.count < max_sections) {
        index = profile.count;
        const double now_ms = elapsed_ms();
        profile.sections[index] = Section{name, now_ms, now_ms, profile.depth, section_colors[index % section_color_count]};
        profile.count++;
    }

    // 積み重ねにも上限がある。あふれた区間は載せない。ただし depth だけは数え続けて、end_section で同じ数だけ戻す
    // The stack also has a limit. Do not push sections that exceed it, but keep counting depth so end_section can pop the same number of times.
    if (profile.depth < max_depth) {
        profile.open[profile.depth] = index;
    }
    profile.depth++;
}

// いちばん最近に始めた区間を終わらせる。終わった時刻を記録して、積み重ねから降ろす
// 直接呼ぶ代わりに、下の ScopedSection を使う
// End the most recently started section. Record its end time and pop it from the stack.
// Use ScopedSection below instead of calling this directly.
void end_section() {
    // begin_section より end_section が多いと、depth が負になって、積み重ねの外を読んでしまう。何もしない
    // Do nothing if end_section is called more times than begin_section. Otherwise, the stack depth would become negative and we would read outside the stack.
    if (profile.depth == 0) {
        return;
    }

    profile.depth--;

    if (profile.depth < max_depth) {
        const int index = profile.open[profile.depth];
        if (index >= 0) {
            profile.sections[index].end_ms = elapsed_ms();
        }
    }
}

// 区間の始まりと終わりを、変数1つにまかせる道具。チャンネルで初めて使う、コンストラクタとデストラクタ
// begin_section と end_section を1組ずつ自分で書くと、途中で return する関数で end_section が呼ばれず、積み重ねが戻らなくなる
// コンストラクタは、この型の変数を作った瞬間に、自動で呼ばれる
// デストラクタは、その変数のあるブロック { } を抜けるときに、自動で呼ばれる。途中で return して抜けるときも、必ず呼ばれる
// A tool that uses one variable to mark the start and end of a section: the channel's first use of constructors and destructors.
// If begin_section and end_section are written by hand as a pair, a return in the middle can skip end_section and leave the stack unbalanced.
// The constructor is called automatically when a variable of this type is created.
// The destructor is called automatically when its block { } ends, even when the function exits early with return.
struct ScopedSection {
    ScopedSection(const char* name) {
        begin_section(name);
    }

    ~ScopedSection() {
        end_section();
    }
};

// 区間が、中に区間を持っているか。始まった順に並んでいるので、次の区間が自分より深ければ、それは自分の中の区間
// Whether a section contains nested sections. Sections are ordered by start time, so the next section is inside this one if its depth is greater.
bool has_child(const FrameProfile& frame, int index) {
    return index + 1 < frame.count && frame.sections[index + 1].depth > frame.sections[index].depth;
}

// 帯を置く場所。(bar_x, bar_y) が左上
// Bar position. (bar_x, bar_y) is the upper-left corner.
const int bar_x = 10;
const int bar_y = 6;
const int bar_width = 300;
const int bar_height = 12;

// 表を置く場所。(table_x, table_y) が左上。table_y は上に用意してある
// Table position. (table_x, table_y) is the upper-left corner. table_y is set above.
const int table_x = 4;
const int table_width = 176;

// 入れ子が1段深くなるごとに、名前を右にずらす幅
// How far to indent the name for each nesting level.
const int indent_width = 8;

// 区間を、横長の帯にする。左がフレームの始まりで、区間の長さに比例した幅で、時間の順に並べる
// 外側の区間は、中の区間と同じ時間を指している。重ねて塗ると二重に数えてしまうので、いちばん内側の区間だけを塗る
// Draw sections as horizontal bars in time order, starting at the beginning of the frame and using widths proportional to their duration.
// An outer section covers the same time as its inner sections. Drawing both would count the same time twice, so draw only the innermost sections.
void draw_bar(Canvas& canvas, const FrameProfile& frame) {
    // 後ろを暗く塗る。区間と区間のあいだの、測っていない隙間は、暗いまま残る
    // Darken the background. Unmeasured gaps between sections stay dark.
    const Color dark = {12, 12, 36};
    fill_rect(canvas, bar_x - 4, bar_y - 4, bar_width + 8, bar_height + 8, dark);

    // 帯の右端にあたる時刻。いちばん遅く終わった区間の、終わりの時刻
    // The time at the right edge of the bar: the end time of the section that finished last.
    double total_ms = 0.0;
    for (int i = 0; i < frame.count; i++) {
        total_ms = std::max(total_ms, frame.sections[i].end_ms);
    }

    // まだ記録がない（最初のフレーム）ときは、下の割り算ができない
    // There is no record for the first frame, so the division below cannot be done.
    if (total_ms <= 0.0) {
        return;
    }

    for (int i = 0; i < frame.count; i++) {
        if (has_child(frame, i)) {
            continue;
        }

        // 時刻を、帯の左端からのピクセル数に直す。全体が total_ms のとき、帯の幅が bar_width
        // Convert a time to pixels from the left edge of the bar. The full time is total_ms and the bar width is bar_width.
        const Section& section = frame.sections[i];
        const int x0 = bar_x + static_cast<int>(std::round(section.start_ms / total_ms * bar_width));
        const int x1 = bar_x + static_cast<int>(std::round(section.end_ms / total_ms * bar_width));
        fill_rect(canvas, x0, bar_y, x1 - x0, bar_height, section.color);
    }
}

// 区間を、表にする。名前は、入れ子の深さの分だけ右にずらし、時間（ミリ秒）は、右端にそろえる
// Draw sections in a table. Indent names by nesting depth and align times (milliseconds) at the right edge.
void draw_table(Canvas& canvas, const FrameProfile& frame) {
    const Color dark = {12, 12, 36};
    const Color white = {255, 255, 255};
    fill_rect(canvas, table_x, table_y, table_width, frame.count * text_line_height + 4, dark);

    // 時間の文字を置く x。"12.34 ms" の8文字ぶんを、表の右端から引く
    // The x position for the time text. Subtract the width of 8 characters ("12.34 ms") from the table's right edge.
    const int ms_x = table_x + table_width - 8 * text_char_width - 4;

    for (int i = 0; i < frame.count; i++) {
        const Section& section = frame.sections[i];
        const int y = table_y + 2 + i * text_line_height;

        // 中に区間を持たない区間には、帯と同じ色の四角を付ける。どの色がどの区間かが分かる
        // Add a square in the same color as the bar for sections that have no nested sections, so each section can be identified by color.
        if (!has_child(frame, i)) {
            fill_rect(canvas, table_x + 3, y + 1, 6, 6, section.color);
        }

        draw_text(canvas, table_x + 12 + section.depth * indent_width, y, section.name, white, 1);

        char buffer[16];
        std::snprintf(buffer, sizeof(buffer), "%5.2f ms", section.end_ms - section.start_ms);
        draw_text(canvas, ms_x, y, buffer, white, 1);
    }
}

// 時計を読み続けて、決めた時間（ミリ秒）だけ待つ。何も描かずに、時間だけがかかる。パソコンの速さが違っても、同じ時間になる
// 時間を測る相手として用意してある。この回の主役ではないので、中身は読まなくてよい
// Wait by reading the clock for a fixed time in milliseconds without drawing. The image stays the same while time passes, regardless of computer speed.
// This is only a stand-in for measuring time, not the focus of this episode, so you can skip its details.
void wait_ms(double ms) {
    const auto start = std::chrono::steady_clock::now();
    std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - start;
    while (elapsed.count() < ms) {
        elapsed = std::chrono::steady_clock::now() - start;
    }
}

// ゲームの裏で動く処理の見立て。この回の主役ではないので、中身は読まなくてよい
// 仕事の量（かかる時間）は、ゆっくり増えたり減ったりする。ゲームでも、画面に映る敵の数などで、1フレームの時間は上下する
// A stand-in for background game work. This is not the focus of this episode, so you can skip its details.
// The workload changes slowly, as it would when the number of visible enemies changes in a game, so frame time rises and falls.
void run_background_work(int frame_number) {
    ScopedSection section("work");

    const int wave_frames = 400;
    const double wave_ms = 6.0;

    // 0 から 1 までを往復する波。frame_number が wave_frames 進むと、1周する
    // A wave that moves back and forth between 0 and 1. It completes one cycle every wave_frames frames.
    const double angle = static_cast<double>(frame_number) * 2.0 * std::numbers::pi / static_cast<double>(wave_frames);
    const double wave = 0.5 - 0.5 * std::cos(angle);

    wait_ms(wave * wave_ms);
}

// ゲームの裏で、90 フレームに1回だけ走る、とても重い処理の見立て。ゲームでいう、オートセーブやデータの読み込み
// ほかのフレームは、何もせずにすぐ戻る。この回の主役ではないので、中身は読まなくてよい
// A stand-in for heavy background work that runs once every 90 frames, such as autosaving or loading data.
// Other frames return immediately without doing anything. This is not the focus of this episode, so you can skip its details.
void run_autosave(int frame_number) {
    ScopedSection section("autosave");

    const int autosave_interval = 90;
    const double autosave_ms = 20.0;

    if (frame_number % autosave_interval != autosave_interval - 1) {
        return;
    }

    wait_ms(autosave_ms);
}

// グラフに出すフレームの数。グラフの幅（ピクセル）と同じにして、1フレームを横1ピクセルに割り当てる
// The number of frames shown in the graph. Match it to the graph width in pixels so each frame uses one horizontal pixel.
const int history_size = 300;

// グラフを置く場所。(graph_x, graph_y) が左上
// 上の帯と表の場所を空けるために、#03 より下に寄せて、低くしてある
// Graph position. (graph_x, graph_y) is the upper-left corner.
// Move it down and make it shorter than in #03 to leave room for the bar and table above.
const int graph_x = 10;
const int graph_y = 116;
const int graph_height = 56;

// グラフの高さにあたる時間（ミリ秒）。上のふちが 30 ms、下のふちが 0 ms
// 目安の線（16.6 ms）と、ふだんのフレームと、飛び出した時間が、全部収まる値にしてある
// Time represented by the graph height, in milliseconds. The top edge is 30 ms and the bottom is 0 ms.
// This range fits the target line (16.6 ms), typical frames, and spikes.
const float graph_max_ms = 30.0f;

// 60fps に収まるかどうかの目安。1000 ms ÷ 60 = 16.6 ms
// fps（1秒あたりの枚数）ではなく、ミリ秒で考える。60fps → 30fps は 16.6 ms → 33.3 ms で、17 ms も遅れる
// 300fps → 250fps は 3.3 ms → 4 ms で、0.67 ms しか違わない。fps の数字は、遅れの大きさを教えてくれない
// The 60 fps target: 1000 ms / 60 = 16.6 ms.
// Think in milliseconds, not fps (frames per second). Going from 60 fps to 30 fps changes 16.6 ms to 33.3 ms, a 17 ms delay.
// Going from 300 fps to 250 fps changes 3.3 ms to 4 ms, only 0.67 ms. The fps number does not show how large the delay is.
const float target_ms = 1000.0f / 60.0f;

// 直近のフレームの時間をためておく入れ物
// A container for recent frame times.
struct FrameHistory {
    // 時間（ミリ秒）。history_size 個の固定の長さで、増やさない
    // Time in milliseconds. Keep a fixed history_size items; do not grow it.
    float times[history_size];
    // 次に書き込む位置。history_size に着いたら 0 に戻る
    // The next write position. Return to 0 when it reaches history_size.
    int next;
    // たまっている数。history_size を超えない
    // The number of stored values. It never exceeds history_size.
    int count;
};

// 新しいフレームの時間を1つ足す
// 配列の端まで書いたら、先頭に戻って、いちばん古いものから順に上書きする。端と端がつながった輪っかのようなので、リングバッファと呼ぶ
// Add one new frame time.
// When the array ends, wrap to the start and overwrite the oldest value, like a ring buffer.
void add_frame_time(FrameHistory& history, float ms) {
    history.times[history.next] = ms;

    // 1つ進める。history_size で割った余りにすると、端まで来たところで 0 に戻る
    // Advance by one. Taking the remainder after dividing by history_size returns to 0 at the end.
    history.next = (history.next + 1) % history_size;

    if (history.count < history_size) {
        history.count++;
    }
}

struct FrameStats {
    float average;
    float maximum;
    float minimum;
};

// ためてある時間の、平均・最大・最小を求める
// 足したり比べたりするだけなので、順番は関係ない。配列の 0 番から count 個を、そのまま見ればよい
// Calculate the average, maximum, and minimum of stored times.
// Only addition and comparison are needed, so order does not matter. Read count values from the start of the array.
FrameStats calc_stats(const FrameHistory& history) {
    // まだ1つもたまっていないときは、0 を返す。平均の割り算ができないため
    // Return 0 when no times have been stored yet. The average cannot be divided by zero.
    if (history.count == 0) {
        return FrameStats{0.0f, 0.0f, 0.0f};
    }

    float sum = 0.0f;
    float maximum = history.times[0];
    float minimum = history.times[0];

    for (int i = 0; i < history.count; i++) {
        const float ms = history.times[i];
        sum += ms;
        maximum = std::max(maximum, ms);
        minimum = std::min(minimum, ms);
    }

    return FrameStats{sum / static_cast<float>(history.count), maximum, minimum};
}

// 時間（ミリ秒）を、グラフの上の y に直す。0 ms がグラフの下のふち、graph_max_ms が上のふち
// 画面の y は下向きなので、下のふちから引く。はみ出すほど大きな値は、上のふちで止める
// Convert a time in milliseconds to a graph y coordinate. 0 ms is the bottom edge and graph_max_ms is the top edge.
// Screen y increases downward, so subtract from the bottom edge. Clamp values that exceed the graph to its top edge.
int to_graph_y(float ms) {
    const float ratio = std::min(ms / graph_max_ms, 1.0f);
    const int height = static_cast<int>(std::round(ratio * static_cast<float>(graph_height - 1)));
    return graph_y + (graph_height - 1) - height;
}

// フレームの時間を、折れ線グラフにする。右が新しく、左が古い
// Draw frame times as a line graph, with newer frames on the right and older frames on the left.
void draw_graph(Canvas& canvas, const FrameHistory& history) {
    // グラフの後ろを暗く塗る。背景の色や点が混ざると、線が読みにくいため。ふちに4ピクセルの余白を付ける
    // Darken the graph background so the background color and points do not make the line hard to read. Leave a 4-pixel margin around the edges.
    const Color dark = {12, 12, 36};
    fill_rect(canvas, graph_x - 4, graph_y - 4, history_size + 8, graph_height + 8, dark);

    // 16.6 ms の目安の線。これを越えたフレームは、60fps に間に合っていない
    // The 16.6 ms target line. Frames above it miss the 60 fps target.
    const int target_y = to_graph_y(target_ms);
    const Color orange = {255, 160, 0};
    draw_line(canvas, graph_x, target_y, graph_x + history_size - 1, target_y, orange);
    draw_text(canvas, graph_x + 2, target_y - 10, "16.6 ms", orange, 1);

    // いちばん古い点が、配列のどこにあるか
    // いっぱいになったあと（count が history_size）は、次に書き込む場所（next）。次に上書きされる点が、いちばん古い点だから
    // まだたまっていないうちは next と count が同じなので、0 番になる
    // The oldest point in the array.
    // Once full (count == history_size), it is the next write position (next), because the next write will overwrite the oldest point.
    // Before it fills, next and count are equal, so the oldest index is 0.
    const int oldest = (history.next + history_size - history.count) % history_size;

    // 古い順に読んで、隣どうしを線で結ぶ。i 番目の点を、左から i ピクセルの場所に置く
    // 配列の端を越えたら 0 に戻るので、読む番号にも % をかける
    // Read points from oldest to newest and connect neighbors with lines. Place point i at pixel i from the left.
    // The array wraps at its end, so use % when calculating the read index.
    const Color green = {80, 255, 120};
    for (int i = 0; i + 1 < history.count; i++) {
        const int a = (oldest + i) % history_size;
        const int b = (oldest + i + 1) % history_size;
        draw_line(canvas, graph_x + i, to_graph_y(history.times[a]), graph_x + i + 1, to_graph_y(history.times[b]), green);
    }
}

int main() {
    Canvas canvas(320, 180, 4);  // 320×180 の絵を、4倍に拡大して表示する / Display a 320x180 image enlarged 4 times.

    // 打つ点の数。この数を変えると、処理の重さが変わる
    // Number of points to draw. Changing this value changes the workload.
    const int point_count = 8000;

    // 直近のフレームの時間。{} で、全部 0 から始める
    // Recent frame times. {} initializes them all to 0.
    FrameHistory history = {};
    int frame_number = 0;

    // 前のフレームが始まった時刻
    // The time the previous frame started.
    auto previous = std::chrono::steady_clock::now();

    // 前のフレームの区間の記録。表と帯には、これを出す
    // 「画面に送る」の時間は、present が終わるまで分からない。表や帯を描く時点では、このフレームの分はまだ揃っていないので、1フレーム遅れで出す
    // The previous frame's section record. Show it in the table and bar.
    // The time for sending the frame is not known until present finishes. The table and bar are drawn before this frame's time is ready, so show it one frame late.
    FrameProfile last_frame = {};

    while (canvas.update()) {
        // ループの先頭で時計を読み、前のフレームの始まりとの差を取る。これが1フレームの時間
        // 1つの処理の前後ではなく、描いて画面に出すところまで全部入る。プレイヤーが待たされる時間は、こちら
        // Read the clock at the start of the loop and subtract the previous frame's start time. This is the time for one frame.
        // It includes the whole frame, through drawing and presenting the image, rather than just one operation. This is the time the player waits.
        const auto now = std::chrono::steady_clock::now();
        const std::chrono::duration<double, std::milli> frame_time = now - previous;
        previous = now;

        // 最初のフレームには、前のフレームがない。ほぼ 0 の値が入り、最小が 0 になってしまうので、足さない
        // The first frame has no previous frame. Its value is almost 0 and would make the minimum 0, so we do not add it.
        if (frame_number > 0) {
            add_frame_time(history, static_cast<float>(frame_time.count()));
        }

        // このフレームの区間の記録を始める
        // Start recording sections for this frame.
        start_frame();

        // { } で囲んだ中が、1つの区間になる。ScopedSection の変数が } で消えるときに、自動で区間が終わる
        // 更新。ゲームの裏の仕事。中の2つの関数にも、それぞれ区間が書いてある
        // The code inside { } is one section. When the ScopedSection variable is destroyed at }, the section ends automatically.
        // Update. Background game work. The two functions inside it each have their own section.
        {
            ScopedSection update_section("update");
            run_background_work(frame_number);
            run_autosave(frame_number);
        }

        // 描画。区間の中に、さらに区間を入れる（入れ子）
        // Drawing. Nesting sections inside other sections.
        {
            ScopedSection draw_section("draw");

            // 画面全体を塗る。赤は x に、緑は y に合わせて 0〜255 に変える
            // draw_text は文字の点だけを打つので、毎フレーム背景を塗り直さないと、前の文字が残る
            // Fill the whole screen. Map x to red and y to green from 0 to 255.
            // draw_text plots only the text pixels, so repaint the background every frame or old text remains.
            {
                ScopedSection background_section("background");
                for (int y = 0; y < canvas.height; y++) {
                    for (int x = 0; x < canvas.width; x++) {
                        const uint8_t r = static_cast<uint8_t>(x * 255 / (canvas.width - 1));
                        const uint8_t g = static_cast<uint8_t>(y * 255 / (canvas.height - 1));
                        set_pixel(canvas, x, y, Color{r, g, 0});
                    }
                }
            }

            {
                ScopedSection points_section("points");
                scatter_points(canvas, point_count);
            }

            // 折れ線グラフと、区間の帯
            // The line graph and section bars.
            {
                ScopedSection graph_section("graph");
                draw_graph(canvas, history);
                draw_bar(canvas, last_frame);
            }

            // 区間の表と、平均・最大・最小の文字
            // The section table and the average, maximum, and minimum text.
            {
                ScopedSection text_section("text");
                draw_table(canvas, last_frame);

                // 平均・最大・最小を、3行で出す。単位はミリ秒
                // 平均だけを見ていると、たまに重いフレームがあっても気づけない。最大も一緒に出す
                // Show the average, maximum, and minimum on three lines, in milliseconds.
                // The average alone can hide an occasional slow frame, so show the maximum too.
                const FrameStats stats = calc_stats(history);
                char buffer[64];
                std::snprintf(buffer, sizeof(buffer), "avg %.2f ms\nmin %.2f ms\nmax %.2f ms", stats.average, stats.minimum, stats.maximum);

                // 表の右隣に、1倍の大きさで描く。後ろを暗く塗らないと、背景に混ざって読めない
                // Draw at 1x scale to the right of the table. Darken the background so the text does not blend into it.
                const Color dark = {12, 12, 36};
                const Color white = {255, 255, 255};
                fill_rect(canvas, stats_x, table_y, stats_width, 3 * text_line_height + 4, dark);
                draw_text(canvas, stats_x + 4, table_y + 2, buffer, white, 1);
            }
        }

        // 画面に送る
        // Present the frame.
        {
            ScopedSection present_section("present");
            canvas.present();
        }

        // このフレームの記録を取っておく。次のフレームで、表と帯に出す
        // Keep this frame's record. Show it in the table and timeline next frame.
        last_frame = profile;
        frame_number++;
    }
}
