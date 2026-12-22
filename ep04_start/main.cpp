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

// ここに、この回で書くものを足していく
//   max_sections・max_depth … 1フレームに記録できる区間の数と、入れ子の深さの上限（定数）
//   Section … 区間1つ分の記録。名前・始まりの時刻・終わりの時刻・入れ子の深さ・色（構造体）
//   FrameProfile … 1フレーム分の記録。区間の配列と、いま開いている区間の積み重ね（構造体）
//   profile … 記録先（グローバル変数。どの関数の中からでも区間を足せるように、1つだけ置く）
//   start_frame … 新しいフレームの記録を始める関数
//   begin_section・end_section … 区間を始める関数と、終わらせる関数
//   （この回の最後で、書き忘れを防ぐ道具を足す）
//   draw_bar … 区間を、色分けした横長の帯にする関数
//   draw_table … 区間を、入れ子の深さだけ字下げした表にする関数
//   bar_x・bar_y・bar_width・bar_height … 帯を置く場所と大きさ（定数。画面の上のふち）
//   table_x・table_width・indent_width … 表を置く場所と幅、入れ子1段ぶんの字下げの幅（定数。table_y は上に用意してある）
// 下の wait_ms・run_background_work・run_autosave は、準備してある関数
// run_background_work と run_autosave の中にも、この回で区間を書く。そのため、この回で書くものは、この3つより上に置く
// Add here what we write in this episode.
//   max_sections, max_depth ... The number of sections one frame can record, and the limit of nesting depth (constants)
//   Section ... The record of one section: name, start time, end time, nesting depth and color (struct)
//   FrameProfile ... The record of one frame: the array of sections, and the stack of sections now open (struct)
//   profile ... Where we record (a global variable. Only one, so any function can add sections)
//   start_frame ... A function that starts recording a new frame
//   begin_section, end_section ... Functions that start and end a section
//   (At the end of this episode, we add a tool that keeps us from forgetting to write something)
//   draw_bar ... A function that draws the sections as a long, color-coded horizontal band
//   draw_table ... A function that draws the sections as a table, indented by nesting depth
//   bar_x, bar_y, bar_width, bar_height ... Where to put the band and its size (constants. The top edge of the screen)
//   table_x, table_width, indent_width ... Where to put the table, its width, and the indent width for one level of nesting
//                                         (constants. table_y is ready above)
// wait_ms, run_background_work and run_autosave below are functions that are ready in advance.
// We also write sections inside run_background_work and run_autosave in this episode.
// So put what we write in this episode above these three.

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

    // この回で、ここに、前のフレームの区間の記録を取っておく last_frame を用意する
    //   「画面に送る」の時間は、present が終わるまで分からない。表や帯を描く時点では、このフレームの分はまだ揃っていないので、1フレーム遅れで出す
    // Add last_frame here in this episode to keep the previous frame's section record.
    // The time for sending the frame is not known until present finishes. The table and bar are drawn before this frame's time is ready, so show it one frame late.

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

        // この回で、ここで start_frame を呼んで、このフレームの区間の記録を始める
        // Call start_frame here in this episode to start recording sections for this frame.

        // この回で、ここから下の処理を、区間に分ける。名前は次のとおり
        //   update … run_background_work と run_autosave を呼ぶところ。この2つの関数の中にも、それぞれ区間を書く（work と autosave）
        //   draw … 背景・点・グラフ・文字の全部。その中に、background・points・graph・text を入れ子にする
        //   present … canvas.present() を呼ぶところ
        // Split the code below into sections in this episode. Use these names:
        // update: where run_background_work and run_autosave are called. Add sections inside both functions too (work and autosave).
        // draw: the background, points, graph, and text. Nest background, points, graph, and text inside it.
        // present: where canvas.present() is called.

        // ゲームの裏で動く処理の見立て。時間だけがかかる
        // A stand-in for background game work. It only takes time.
        run_background_work(frame_number);
        run_autosave(frame_number);

        // 画面全体を塗る。赤は x に、緑は y に合わせて 0〜255 に変える
        // draw_text は文字の点だけを打つので、毎フレーム背景を塗り直さないと、前の文字が残る
        // Fill the whole screen. Map x to red and y to green from 0 to 255.
        // draw_text plots only the text pixels, so repaint the background every frame or old text remains.
        for (int y = 0; y < canvas.height; y++) {
            for (int x = 0; x < canvas.width; x++) {
                const uint8_t r = static_cast<uint8_t>(x * 255 / (canvas.width - 1));
                const uint8_t g = static_cast<uint8_t>(y * 255 / (canvas.height - 1));
                set_pixel(canvas, x, y, Color{r, g, 0});
            }
        }

        // 点を打つ。前の回では、この処理だけの時間を測っていた。この回は、フレーム全体の時間を測る
        // Draw points. The previous episode measured only this operation; this episode measures the whole frame.
        scatter_points(canvas, point_count);

        draw_graph(canvas, history);

        // この回で、ここで draw_bar を呼んで、前のフレームの区間を、画面の上の空いたところに、帯にして描く
        // Call draw_bar here in this episode to draw the previous frame's sections as a bar in the empty space at the top of the screen.

        // この回で、ここで draw_table を呼んで、前のフレームの区間を、画面の左上の空いたところ（下の平均・最大・最小の文字の左）に、表にして描く
        // Call draw_table here in this episode to draw the previous frame's sections as a table in the empty upper-left area, to the left of the average, maximum, and minimum.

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

        canvas.present();

        // この回で、ここで、このフレームの記録を last_frame に取っておく。次のフレームで、表と帯に出す
        // Keep this frame's record in last_frame here. Show it in the table and bar next frame.
        frame_number++;
    }
}
