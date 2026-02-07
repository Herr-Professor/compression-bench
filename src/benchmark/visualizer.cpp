#include "benchmark/visualizer.h"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <unordered_map>

namespace benchmark::visualizer {

namespace {

std::string escape_html(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (const char c : s) {
        switch (c) {
            case '&':
                out += "&amp;";
                break;
            case '<':
                out += "&lt;";
                break;
            case '>':
                out += "&gt;";
                break;
            case '"':
                out += "&quot;";
                break;
            default:
                out.push_back(c);
                break;
        }
    }
    return out;
}

std::string bar(double value, double max_value, std::size_t width = 30) {
    if (max_value <= 0.0) {
        return std::string(width, ' ');
    }
    const std::size_t filled = static_cast<std::size_t>((value / max_value) * static_cast<double>(width));
    return std::string(filled, '#') + std::string(width - filled, ' ');
}

}  // namespace

void print_terminal_report(const std::vector<Result>& results) {
    if (results.empty()) {
        std::cout << "No benchmark results available.\n";
        return;
    }

    std::cout << "\n+----------------------------------------------------------------------------------+\n";
    std::cout << "|                         COMPRESSION BENCHMARK RESULTS                           |\n";
    std::cout << "+----------------+-----------+---------+-----------+-------------+----------------+\n";
    std::cout << "| Algorithm      | Ratio     | Size KB | Comp MB/s | Decomp MB/s | Memory MB      |\n";
    std::cout << "+----------------+-----------+---------+-----------+-------------+----------------+\n";

    double max_ratio = 0.0;
    for (const auto& r : results) {
        max_ratio = std::max(max_ratio, r.compression_ratio);

        std::cout << "| " << std::left << std::setw(14) << r.algorithm << " | " << std::right << std::setw(7)
                  << std::fixed << std::setprecision(2) << r.compression_ratio << "x | " << std::setw(7)
                  << (r.compressed_size / 1024) << " | " << std::setw(9) << std::setprecision(1)
                  << r.compress_speed_mbps << " | " << std::setw(11) << r.decompress_speed_mbps << " | "
                  << std::setw(14) << std::setprecision(2)
                  << (static_cast<double>(r.peak_memory_bytes) / (1024.0 * 1024.0)) << " |\n";
    }

    std::cout << "+----------------+-----------+---------+-----------+-------------+----------------+\n\n";

    std::unordered_map<std::string, double> by_algo;
    for (const auto& r : results) {
        by_algo[r.algorithm] = std::max(by_algo[r.algorithm], r.compression_ratio);
    }

    std::vector<std::pair<std::string, double>> rows(by_algo.begin(), by_algo.end());
    std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b) { return a.second > b.second; });

    std::cout << "Compression Ratio Comparison:\n";
    for (const auto& [name, ratio] : rows) {
        std::cout << std::left << std::setw(10) << name << " " << bar(ratio, max_ratio) << " " << std::fixed
                  << std::setprecision(2) << ratio << "x\n";
    }
    std::cout << '\n';
}

void write_csv_report(const std::vector<Result>& results, const std::string& path) {
    std::ofstream out(path);
    out << "algorithm,file,file_type,original_size,compressed_size,compression_ratio,compress_speed_mbps,decompress_speed_mbps,peak_memory_bytes,cpu_usage_percent,token_count,literal_count,match_count\n";
    for (const auto& r : results) {
        out << r.algorithm << ',' << r.file << ',' << r.file_type << ',' << r.original_size << ',' << r.compressed_size
            << ',' << std::fixed << std::setprecision(6) << r.compression_ratio << ',' << r.compress_speed_mbps << ','
            << r.decompress_speed_mbps << ',' << r.peak_memory_bytes << ',' << r.cpu_usage_percent << ','
            << r.token_count << ',' << r.literal_count << ',' << r.match_count << '\n';
    }
}

void write_html_report(const std::vector<Result>& results, const std::string& path) {
    std::ofstream out(path);

    std::ostringstream json_rows;
    json_rows << '[';
    for (std::size_t i = 0; i < results.size(); ++i) {
        const auto& r = results[i];
        if (i > 0) {
            json_rows << ',';
        }
        json_rows << "{"
                  << "\"algorithm\":\"" << escape_html(r.algorithm) << "\"," << "\"file\":\""
                  << escape_html(r.file) << "\"," << "\"file_type\":\"" << escape_html(r.file_type) << "\","
                  << "\"ratio\":" << r.compression_ratio << ',' << "\"comp\":" << r.compress_speed_mbps << ','
                  << "\"decomp\":" << r.decompress_speed_mbps << ',' << "\"orig\":" << r.original_size << ','
                  << "\"size\":" << r.compressed_size << "}";
    }
    json_rows << ']';

    out << "<!doctype html>\n"
        << "<html lang=\"en\">\n"
        << "<head>\n"
        << "  <meta charset=\"utf-8\" />\n"
        << "  <meta name=\"viewport\" content=\"width=device-width, initial-scale=1\" />\n"
        << "  <title>Compression Benchmark Report</title>\n"
        << "  <script src=\"https://cdn.jsdelivr.net/npm/chart.js\"></script>\n"
        << "  <style>\n"
        << "    :root { --bg:#f7f3e9; --panel:#fffaf0; --ink:#1f2933; --accent:#1f7a8c; --accent2:#bf4e30; }\n"
        << "    body { margin:0; font-family: 'IBM Plex Sans', 'Segoe UI', sans-serif; background: radial-gradient(circle at 20% 10%, #fff7dc, #f0e7d8 55%, #e5ddcf); color:var(--ink); }\n"
        << "    .wrap { max-width: 1100px; margin: 0 auto; padding: 24px; }\n"
        << "    .card { background:var(--panel); border:1px solid #d7cbb5; border-radius:14px; padding:16px; margin-bottom:18px; box-shadow: 0 6px 20px rgba(0,0,0,0.08); }\n"
        << "    h1 { font-family: 'Bitter', Georgia, serif; margin-top:0; }\n"
        << "    table { width:100%; border-collapse:collapse; }\n"
        << "    th, td { padding:8px 10px; border-bottom:1px solid #eadfce; font-size:14px; }\n"
        << "    th { text-align:left; cursor:pointer; }\n"
        << "    .grid { display:grid; grid-template-columns: 1fr 1fr; gap:16px; }\n"
        << "    @media (max-width:900px){ .grid{ grid-template-columns:1fr;} }\n"
        << "  </style>\n"
        << "</head>\n"
        << "<body>\n"
        << "  <div class=\"wrap\">\n"
        << "    <div class=\"card\"><h1>Compression Benchmark Report</h1><p>Interactive overview of ratio/speed tradeoffs.</p></div>\n"
        << "    <div class=\"grid\">\n"
        << "      <div class=\"card\"><canvas id=\"ratioChart\"></canvas></div>\n"
        << "      <div class=\"card\"><canvas id=\"scatterChart\"></canvas></div>\n"
        << "    </div>\n"
        << "    <div class=\"card\">\n"
        << "      <table id=\"results\">\n"
        << "        <thead><tr><th>Algorithm</th><th>File</th><th>Category</th><th>Ratio</th><th>Comp MB/s</th><th>Decomp MB/s</th></tr></thead>\n"
        << "        <tbody></tbody>\n"
        << "      </table>\n"
        << "    </div>\n"
        << "  </div>\n"
        << "<script>\n"
        << "const rows = "
        << json_rows.str() << ";\n"
        << "const tbody = document.querySelector('#results tbody');\n"
        << "rows.forEach(r => { const tr = document.createElement('tr'); tr.innerHTML = `<td>${r.algorithm}</td><td>${r.file}</td><td>${r.file_type}</td><td>${r.ratio.toFixed(2)}x</td><td>${r.comp.toFixed(1)}</td><td>${r.decomp.toFixed(1)}</td>`; tbody.appendChild(tr); });\n"
        << "const byAlgo = {}; rows.forEach(r=>{ if(!byAlgo[r.algorithm]) byAlgo[r.algorithm]=[]; byAlgo[r.algorithm].push(r); });\n"
        << "const labels = Object.keys(byAlgo);\n"
        << "const avgRatio = labels.map(a=>byAlgo[a].reduce((s,v)=>s+v.ratio,0)/byAlgo[a].length);\n"
        << "new Chart(document.getElementById('ratioChart'), { type:'bar', data:{ labels, datasets:[{ label:'Avg Compression Ratio', data:avgRatio, backgroundColor:'#1f7a8c' }] }, options:{ responsive:true } });\n"
        << "new Chart(document.getElementById('scatterChart'), { type:'scatter', data:{ datasets: labels.map((a,i)=>({ label:a, data:byAlgo[a].map(v=>({x:v.ratio,y:v.comp})), pointRadius:5 })) }, options:{ scales:{ x:{ title:{display:true, text:'Compression Ratio'} }, y:{ title:{display:true,text:'Compression MB/s'} } } } });\n"
        << "</script>\n"
        << "</body></html>\n";
}

}  // namespace benchmark::visualizer
