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

// ゲームの裏で動く処理の見立て。この回の主役ではないので、中身は読まなくてよい
// 仕事の量（かかる時間）は、ふだんはゆっくり増えたり減ったりする。ゲームでも、画面に映る敵の数などで、1フレームの時間は上下する
// さらに 90 フレームに1回だけ、とても重くなる。ゲームでいう、たまに走る重い処理（データの読み込みなど）
// 何も描かずに、決めた時間だけ時計を読み続けて待つ。絵は変わらずに、時間だけがかかる。パソコンの速さが違っても、同じ時間になる
// A stand-in for background game work. This is not the focus of this episode, so you can skip its details.
// The workload changes slowly, as it would when the number of visible enemies changes in a game, so frame time rises and falls.
// It also gets very heavy once every 90 frames, like occasional game work such as loading data.
// Wait by reading the clock for a fixed time without drawing anything. The image stays the same while time passes, regardless of computer speed.
void run_background_work(int frame_number) {
    const int wave_frames = 400;
    const double wave_ms = 6.0;
    const int heavy_interval = 90;
    const double heavy_ms = 20.0;

    // 0 から 1 までを往復する波。frame_number が wave_frames 進むと、1周する
    // A wave that moves back and forth between 0 and 1. It completes one cycle every wave_frames frames.
    const double angle = static_cast<double>(frame_number) * 2.0 * std::numbers::pi / static_cast<double>(wave_frames);
    const double wave = 0.5 - 0.5 * std::cos(angle);

    double work_ms = wave * wave_ms;
    if (frame_number % heavy_interval == heavy_interval - 1) {
        work_ms = heavy_ms;
    }

    const auto start = std::chrono::steady_clock::now();
    std::chrono::duration<double, std::milli> elapsed = std::chrono::steady_clock::now() - start;
    while (elapsed.count() < work_ms) {
        elapsed = std::chrono::steady_clock::now() - start;
    }
}

// ここに、この回で書くものを足していく
//   history_size … グラフに出すフレームの数（定数。グラフの幅と同じにする）
//   graph_x・graph_y・graph_height … グラフを置く場所（定数）
//   graph_max_ms … グラフの高さにあたる時間（ミリ秒。定数）
//   target_ms … 60fps の目安（16.6 ミリ秒。定数）
//   FrameHistory … 直近のフレームの時間をためておく入れ物。固定の長さの配列と、次に書き込む位置と、たまっている数（構造体）
//   add_frame_time … 新しい時間を1つ足す関数。配列の端まで書いたら、先頭に戻って上書きする（リングバッファ）
//   FrameStats … 平均・最大・最小（構造体）
//   calc_stats … ためた時間から、平均・最大・最小を求める関数
//   to_graph_y … 時間（ミリ秒）を、グラフの上の y に直す関数
//   draw_graph … 折れ線グラフと、16.6 ミリ秒の目安の線を描く関数
// Add the items written in this episode here.
// history_size: number of frames shown in the graph (constant; match the graph width).
// graph_x, graph_y, graph_height: graph position (constants).
// graph_max_ms: time represented by the graph height, in milliseconds (constant).
// target_ms: 60 fps target, 16.6 ms (constant).
// FrameHistory: fixed-size array of recent frame times, its next write position, and the number of stored times (struct).
// add_frame_time: add one time. When the array ends, wrap to the start and overwrite the oldest value (ring buffer).
// FrameStats: average, maximum, and minimum (struct).
// calc_stats: calculate the average, maximum, and minimum of stored times.
// to_graph_y: convert a time in milliseconds to a graph y coordinate.
// draw_graph: draw the line graph and the 16.6 ms target line.

int main() {
    Canvas canvas(320, 180, 4);  // 320×180 の絵を、4倍に拡大して表示する / Display a 320x180 image enlarged 4 times.

    // 打つ点の数。この数を変えると、処理の重さが変わる
    // Number of points to draw. Changing this value changes the workload.
    const int point_count = 8000;

    // この回で、ここに、直近のフレームの時間をためる history と、フレームの番号 frame_number と、前のフレームが始まった時刻 previous を用意する
    // Add history for recent frame times, frame_number, and previous (the time the previous frame started) here in this episode.

    while (canvas.update()) {
        // この回で、ここ（ループの先頭）で時計を読み、前のフレームの始まりとの差を、history に足す
        //   最初のフレームには「前のフレーム」がないので、足さない
        // この回で、ここで run_background_work を呼んで、ゲームの裏の仕事を走らせる（絵には出ない。時間だけがかかる）
        // Read the clock at the start of the loop and add the difference from the previous frame's start to history here in this episode.
        // There is no previous frame for the first frame, so do not add a time.
        // Call run_background_work here in this episode to run background game work (it does not appear in the image; it only takes time).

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

        // 点を打つ処理の前後で、時計を読む。型が長いので auto で受ける
        // steady_clock は、測るための時計。system_clock は時刻合わせで戻ることがあり、差を取ると負になりうる
        // Read the clock before and after drawing points. Store it with auto because the type is long.
        // steady_clock is for measuring time. system_clock can move backward when the time is adjusted, making the difference negative.
        const auto start = std::chrono::steady_clock::now();
        scatter_points(canvas, point_count);
        const auto end = std::chrono::steady_clock::now();

        // 差を、小数のミリ秒で受け取る。duration<double, std::milli> は「double で数える、ミリ秒の時間」
        // std::chrono::milliseconds のような整数のミリ秒にすると、1 ミリ秒より短い分が切り捨てられる
        // Receive the difference as a fractional number of milliseconds. duration<double, std::milli> means a duration in milliseconds counted as a double.
        // Using integer milliseconds such as std::chrono::milliseconds truncates fractions shorter than 1 ms.
        const std::chrono::duration<double, std::milli> elapsed = end - start;

        // この回で、ここで draw_graph を呼んで、グラフを描く
        // この回で、下の測り方（start・end・elapsed）と、点の数と時間を出す文字は、フレームの時間の平均・最大・最小を出す文字に差し替える
        //   1つの処理の時間ではなく、1フレーム全体の時間を測るため
        // Call draw_graph here in this episode to draw the graph.
        // Replace the measurements (start, end, elapsed) and the point count and time text with the average, maximum, and minimum frame times.
        //   Measure the whole frame, not just one operation.

        // 点の数と、かかった時間を、2行の文字列にする。%.2f は小数点以下2桁の小数
        // かかった時間は、毎フレーム少しずつちがう。1回の値だけで決めつけない
        // Format the point count and elapsed time as two lines of text. %.2f prints two digits after the decimal point.
        // Elapsed time changes slightly every frame, so do not judge it from a single reading.
        char buffer[64];
        std::snprintf(buffer, sizeof(buffer), "points %d\ntime %.2f ms", point_count, elapsed.count());

        // 左上に、2倍の大きさで描く。画面のふちから4ピクセル空ける
        // Draw at the top-left at 2x size, with a 4-pixel margin from the screen edge.
        const Color white = {255, 255, 255};
        draw_text(canvas, 4, 4, buffer, white, 2);

        canvas.present();
    }
}
