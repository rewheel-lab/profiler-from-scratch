#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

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

int main() {
    Canvas canvas(320, 180, 4);  // 320×180 の絵を、4倍に拡大して表示する / Display a 320x180 image enlarged 4 times.

    // 打つ点の数。この数を変えると、処理の重さが変わる
    // Number of points to draw. Changing this value changes the workload.
    const int point_count = 8000;

    while (canvas.update()) {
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
