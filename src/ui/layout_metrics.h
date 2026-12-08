#pragma once

// Where the results chart sits on its page, below the toolbar: margins round
// it, then under it the legend and the status bar. The scan page puts its
// dial in the same place, so the animation turns into the chart.
struct ChartFrame {
    static constexpr int Left = 16, Top = 10, Right = 16, Bottom = 8;
    static constexpr int LegendGap = 6;    // chart to legend
    static constexpr int StatusBar = 32;   // the bar along the foot
};
