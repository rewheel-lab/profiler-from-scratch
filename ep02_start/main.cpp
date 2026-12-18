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

    // この回で、ここに、打つ点の数を入れる変数 point_count を用意する（この数を変えると、処理の重さが変わる）
    // Add the point_count variable here in this episode to set how many points to draw. Changing this value changes the workload.

    while (canvas.update()) {
        // 画面全体を塗る。赤は x に、緑は y に合わせて 0〜255 に変える
        // Fill the screen. Set red from x and green from y, each from 0 to 255.
        for (int y = 0; y < canvas.height; y++) {
            for (int x = 0; x < canvas.width; x++) {
                const uint8_t r = static_cast<uint8_t>(x * 255 / (canvas.width - 1));
                const uint8_t g = static_cast<uint8_t>(y * 255 / (canvas.height - 1));
                set_pixel(canvas, x, y, Color{r, g, 0});
            }
        }

        // この回で、ここで scatter_points を呼んで、かかった時間を測り、画面に出す
        //   時計を読む … <chrono> の std::chrono::steady_clock::now() を、処理の前と後で1回ずつ呼ぶ
        //   差をミリ秒にする … 後の時刻から前の時刻を引いて、ミリ秒の時間にする
        //   画面に出す … 点の数とかかった時間を文字列にして、draw_text（text.h）で左上に描く
        // この回で、下の白い縦線は消す。文字と重なって読めないため
        // Call scatter_points here in this episode, measure its time, and show it on screen.
        //   Read the clock: call std::chrono::steady_clock::now() from <chrono> once before and once after the operation.
        //   Convert the difference to milliseconds by subtracting the earlier time from the later time.
        //   Show it on screen: format the point count and elapsed time as text and draw it at the upper left with draw_text (text.h).
        // Remove the white vertical line below in this episode. It overlaps the text and makes it hard to read.

        // x = 100 に白い縦線を引く。y は 0 〜 height - 1 なので、< で止める
        // Draw a white vertical line at x = 100. Since y runs from 0 to height - 1, stop with <.
        const Color white = {255, 255, 255};
        for (int y = 0; y < canvas.height; y++) {
            set_pixel(canvas, 100, y, white);
        }

        canvas.present();
    }
}
