# profiler-from-scratch

This repository contains the code for a video series on the Rewheel Lab YouTube channel. In the series, we build a profiler in C++ from scratch. A profiler helps us see which parts of a program take the most time.

We start by measuring time and showing the results on screen. Then we add graphs, bars for timed sections, a timeline with lanes for multiple threads, and the cost of measurement itself: the more you measure, the slower it gets.

Code is added for each episode as the videos are published.

## What you need
- Visual Studio Community with the Desktop development with C++ workload installed

That is all you need. No other tools or libraries are used.

## How to run the code
1. Click the green "Code" button on this page, then choose "Download ZIP".
2. Right-click the downloaded ZIP file and choose "Extract All".
3. Open the folder for the episode you want to see, then double-click its `.sln` file.
4. When Visual Studio opens, press F5.

## Tools from other series
Starting in Episode 2, we use `text.h` and `text.cpp` (`draw_text`) to show numbers and text on screen. These files are copied as they are from Episode 2 of the "Font Renderer from Scratch in C++" series, where we draw numbers with pixel-art text.
That episode explains how the text tool works. In this series, we only use it to draw text, so you can follow along without reading its code.

Starting in Episode 3, we use `draw_line`, a function that draws a line. It is copied as it is into `main.cpp` from Episode 2 of the "Rasterizer from Scratch in C++" series, where we draw a line.

## Episode folders
Each episode has two folders:

- `epXX_start` ... The starter code for the episode. You can follow the video and build the code from here.
- `epXX_done` ... The code as it is at the end of the episode. If something does not work, compare your code with this version.

If you get stuck in an earlier episode, you can catch up by starting from the next episode's `_start` folder. You are also free to use this code for classes or study groups (MIT License).
