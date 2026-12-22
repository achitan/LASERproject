#define NOMINMAX
#include <windows.h>
#include <conio.h>
#include <io.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>

#include "SpectrumPlotter.h"

namespace {
	const int MARGIN = 9;//characters taken by the intensity axis

	std::string unquote(std::string field) {
		field.erase(std::remove(field.begin(), field.end(), '"'), field.end());
		return field;
	}

	std::string number(double value, const char* format = "%.1f") {
		char text[32];
		std::snprintf(text, sizeof(text), format, value);
		return text;
	}
}

SpectrumPlotter::SpectrumPlotter(const std::string& symbol, int ion, double minWl, double maxWl) {
	std::ifstream in("spectraVisibleEmissions.txt", std::ios::in);
	if (!in)
		std::cout << "WARNING: spectraVisibleEmissions.txt NOT FOUND" << std::endl;

	std::string line;
	while (std::getline(in, line)) {
		//columns: element, spectrum number, observed wavelength, uncertainty, Ritz wavelength, uncertainty, intensity
		std::stringstream row(line);
		std::string field[7];
		for (auto& f : field)
			std::getline(row, f, '\t');
		if (field[0] != symbol || (ion && std::atoi(field[1].c_str()) != ion))
			continue;
		double wl = std::atof(unquote(field[2]).c_str());
		if (wl <= 0)
			wl = std::atof(unquote(field[4]).c_str());//no observed value, use the computed one
		if (wl <= 0 || (minWl && wl < minWl) || (maxWl && wl > maxWl))
			continue;
		this->m_Lines.push_back({ wl, std::atof(unquote(field[6]).c_str()) });
	}

	this->m_Title = symbol + (ion ? " (spectrum " + std::to_string(ion) + ")" : " (all ions)");
	if (this->m_Lines.empty())
		return;
	auto ends = std::minmax_element(this->m_Lines.begin(), this->m_Lines.end(),
		[](const SpectralLine& a, const SpectralLine& b) { return a.wavelength < b.wavelength; });
	this->m_Min = minWl ? minWl : ends.first->wavelength;
	this->m_Max = maxWl ? maxWl : ends.second->wavelength;
	if (this->m_Max <= this->m_Min) {//a single line, give it some room
		this->m_Min -= 1;
		this->m_Max += 1;
	}
}

SpectrumPlotter::SpectrumPlotter(const std::string& title, const std::vector<SpectralLine>& lines)
	: m_Title(title), m_Lines(lines), m_Linear(true) {
	if (this->m_Lines.empty())
		return;
	auto ends = std::minmax_element(this->m_Lines.begin(), this->m_Lines.end(),
		[](const SpectralLine& a, const SpectralLine& b) { return a.wavelength < b.wavelength; });
	//some room on both sides so that the outer lines do not sit on the edges
	double padding = std::max(10., (ends.second->wavelength - ends.first->wavelength) * 0.05);
	this->m_Min = ends.first->wavelength - padding;
	this->m_Max = ends.second->wavelength + padding;
}

std::string SpectrumPlotter::M_Render(int width, int height, bool colour) const {
	const int columns = width - MARGIN;
	const int rows = height - 4;//title, axis, wavelength labels, footer
	if (columns < 20 || rows < 3)
		return std::string("Window too small").substr(0, std::max(width, 0)) + "\n";

	//intensities span many orders of magnitude, so the vertical axis is logarithmic
	double low = 0, high = 0;
	for (const auto& l : this->m_Lines) {
		if (l.intensity <= 0)
			continue;
		double value = this->m_Linear ? l.intensity : std::log10(l.intensity);
		if (high == 0 && low == 0)
			low = high = value;
		low = std::min(low, value);
		high = std::max(high, value);
	}

	if (this->m_Linear)
		low = 0;//the axis starts at zero
	std::vector<bool> visible(columns, false);
	std::vector<int> bars(columns, 0);//height of the strongest line falling in each column
	for (const auto& l : this->m_Lines) {
		int column = static_cast<int>(std::lround((l.wavelength - this->m_Min) / (this->m_Max - this->m_Min) * (columns - 1)));
		int bar = 1;//lines with no listed intensity still show
		if (l.intensity > 0) {
			double value = this->m_Linear ? l.intensity : std::log10(l.intensity);
			bar = high > low ? 1 + static_cast<int>(std::lround((value - low) / (high - low) * (rows - 1))) : rows;
		}
		bars[column] = std::max(bars[column], bar);
		if (l.wavelength >= 380 && l.wavelength <= 750)
			visible[column] = true;
	}

	std::string out = (this->m_Title + ", " + std::to_string(this->m_Lines.size()) + (this->m_Linear ? " lines" : " lines, log intensity")).substr(0, width) + "\n";
	for (int row = rows; row >= 1; --row) {
		std::string label;
		if (high > 0 && (row == rows || row == 1 || row == (rows + 1) / 2))
		{
			double value = low + (high - low) * (row - 1) / (rows - 1);
			label = number(this->m_Linear ? value : std::pow(10, value), "%.1e");
		}
		out += std::string(MARGIN - 2 - std::min<size_t>(label.size(), MARGIN - 2), ' ') + label + " |";
		for (int column = 0; column < columns; ++column) {
			if (bars[column] < row)
				out += ' ';
			else if (colour && visible[column])
				out += "\x1b[32m|\x1b[0m";
			else
				out += '|';
		}
		out += "\n";
	}

	std::string axis(columns, '-');
	std::string labels(columns, ' ');
	const int ticks = std::max(2, columns / 16 + 1);
	for (int i = 0; i < ticks; ++i) {
		int column = i * (columns - 1) / (ticks - 1);
		axis[column] = '+';
		std::string text = number(this->m_Min + (this->m_Max - this->m_Min) * column / (columns - 1));
		int start = std::max(0, std::min(column - static_cast<int>(text.size()) / 2, columns - static_cast<int>(text.size())));
		labels.replace(start, text.size(), text);
	}
	out += std::string(MARGIN - 1, ' ') + "+" + axis + "\n";
	out += std::string(MARGIN, ' ') + labels + "\n";
	return out;
}

void SpectrumPlotter::M_Show() const {
	HANDLE console = GetStdHandle(STD_OUTPUT_HANDLE);
	CONSOLE_SCREEN_BUFFER_INFO info;
	DWORD mode = 0;
	bool interactive = _isatty(_fileno(stdin)) && GetConsoleMode(console, &mode)
		&& SetConsoleMode(console, mode | ENABLE_PROCESSED_OUTPUT | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
	if (!interactive) {
		std::cout << this->M_Render(100, 30);
		return;
	}

	std::cout << "\x1b[?1049h\x1b[?25l";//separate screen, no cursor
	int width = 0, height = 0;
	while (true) {
		if (GetConsoleScreenBufferInfo(console, &info)) {
			int newWidth = info.srWindow.Right - info.srWindow.Left + 1;
			int newHeight = info.srWindow.Bottom - info.srWindow.Top + 1;
			if (newWidth != width || newHeight != height) {
				width = newWidth;
				height = newHeight;
				//one column short of the window so that no line wraps
				std::cout << "\x1b[2J\x1b[H" << this->M_Render(width - 1, height)
					<< std::string("q: quit").substr(0, std::max(width - 1, 0)) << std::flush;
			}
		}
		if (_kbhit()) {
			int key = _getch();
			if (key == 'q' || key == 'Q' || key == 27)
				break;
		}
		Sleep(100);
	}
	std::cout << "\x1b[?25h\x1b[?1049l" << std::flush;
	SetConsoleMode(console, mode);
}

int runPlotCommand(int argc, char* argv[]) {
	//argv: program, "plot", symbol, then optionally the ion and/or the range
	int extra = argc - 3;
	if (extra < 0 || extra > 3) {
		std::cout << "usage: LASERproject plot <symbol> [ion] [min_nm max_nm]" << std::endl;
		return EXIT_FAILURE;
	}
	int ion = extra % 2 ? std::atoi(argv[3]) : 0;
	double minWl = extra >= 2 ? std::atof(argv[argc - 2]) : 0;
	double maxWl = extra >= 2 ? std::atof(argv[argc - 1]) : 0;
	if ((extra % 2 && ion <= 0) || (extra >= 2 && (minWl <= 0 || maxWl <= minWl))) {
		std::cout << "the ion must be a positive number and the range 0 < min_nm < max_nm" << std::endl;
		return EXIT_FAILURE;
	}

	SpectrumPlotter plotter(argv[2], ion, minWl, maxWl);
	if (plotter.M_Empty()) {
		std::cout << "no spectral lines found for " << argv[2] << std::endl;
		return EXIT_FAILURE;
	}
	plotter.M_Show();
	return EXIT_SUCCESS;
}
