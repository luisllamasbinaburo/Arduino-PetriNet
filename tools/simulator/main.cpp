// PetriNet simulator: runs the real library on a PC and records the token game
// as animated SVG files (the images of the README).
//
// Each net below mirrors one of the examples. A script drives it step by step
// (events, time passing), the real PetriNet::Update() decides what fires, and
// every step becomes one frame of the animation.

#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>
#include "PetriNetLib.h"

// --------------------------------------------------------------------------
// Fake Arduino environment for the conditions and actions
// --------------------------------------------------------------------------

static unsigned long now = 0;          // fake millis()
static unsigned long stateStart = 0;
static bool elapsed(unsigned long ms) { return now - stateStart >= ms; }

static char event = 0;                 // current input event ('A', 'B', 'P'...)
static unsigned firedMask = 0;         // transitions fired in this step

template<int N> static void Fired() { firedMask |= 1u << N; stateStart = now; }

// --------------------------------------------------------------------------
// Drawing model
// --------------------------------------------------------------------------

struct Pt { double x, y; };

struct PlaceView { const char* label; double x, y; const char* color; };

struct TransitionView
{
	const char* label;
	double x, y;
	double height;                     // bar height (taller for synchronizations)
	const char* note;                  // condition shown under the bar (may be null)
	double noteDy;
	double labelDx;                    // horizontal shift of the label (to dodge arcs)
};

struct ArcView
{
	bool fromPlace;                    // place -> transition, or transition -> place
	int place, transition;
	std::vector<Pt> via;               // optional waypoints
};

struct Frame
{
	std::vector<int> marks;
	unsigned fired;
	std::string caption;
};

struct Net
{
	const char* file;
	double width, height;
	std::vector<PlaceView> places;
	std::vector<TransitionView> transitions;
	std::vector<ArcView> arcs;
	std::vector<std::string> extras;   // extra raw SVG (annotations)
	std::vector<Frame> frames;
	double frameSeconds;
};

static const double R = 26;            // place radius
static const double BAR_W = 12;

// Registers a transition in both the real net and the drawing
static void AddTransition(Net& view, PetriNet& net, int t,
	const uint8_t* in, uint8_t nIn, const uint8_t* out, uint8_t nOut,
	PetriNet::PetriNetCondition cond, PetriNet::PetriNetAction act)
{
	net.SetTransition(t, in, nIn, out, nOut, cond, act);
	for (int i = 0; i < nIn; i++)  view.arcs.push_back({ true, in[i], t, {} });
	for (int i = 0; i < nOut; i++) view.arcs.push_back({ false, out[i], t, {} });
}

static void Via(Net& view, bool fromPlace, int place, int t, std::vector<Pt> pts)
{
	for (auto& a : view.arcs)
		if (a.fromPlace == fromPlace && a.place == place && a.transition == t) a.via = pts;
}

static void Record(Net& view, PetriNet& net, const std::string& caption)
{
	Frame f;
	for (int p = 0; p < net.GetNumStates(); p++) f.marks.push_back(net.GetMarkup(p));
	f.fired = firedMask;
	f.caption = caption;
	view.frames.push_back(f);
}

// One simulation step: time passes, an event happens, the net updates
static void Step(Net& view, PetriNet& net, unsigned long advanceMs, char ev, const std::string& caption)
{
	now += advanceMs;
	event = ev;
	firedMask = 0;
	net.Update();
	event = 0;

	std::printf("  t=%5lu  ev=%c  fired:", now, ev ? ev : '-');
	for (int t = 0; t < net.GetNumTransitions(); t++) if (firedMask & (1u << t)) std::printf(" T%d", t);
	std::printf("   marks:");
	for (int p = 0; p < net.GetNumStates(); p++) std::printf("%d", net.GetMarkup(p));
	std::printf("   | %s\n", caption.c_str());

	Record(view, net, caption);
}

// --------------------------------------------------------------------------
// SVG output
// --------------------------------------------------------------------------

static const char* BG       = "#0b1220";
static const char* GRID     = "#ffffff";
static const char* ARC      = "#64748b";
static const char* PLACE    = "#60a5fa";
static const char* TEXT     = "#e2e8f0";
static const char* MUTED    = "#94a3b8";
static const char* TOKEN    = "#facc15";
static const char* FIRE     = "#4ade80";

static std::string Fmt(const char* f, ...)
{
	char buf[1024];
	va_list args;
	va_start(args, f);
	std::vsnprintf(buf, sizeof(buf), f, args);
	va_end(args);
	return buf;
}

static std::string Escape(const std::string& s)
{
	std::string r;
	for (char c : s)
	{
		if (c == '&') r += "&amp;";
		else if (c == '<') r += "&lt;";
		else if (c == '>') r += "&gt;";
		else r += c;
	}
	return r;
}

// Point where the segment from 'inside' towards 'outside' leaves the place circle
static Pt ClipCircle(Pt c, Pt toward, double r)
{
	double dx = toward.x - c.x, dy = toward.y - c.y;
	double d = std::sqrt(dx * dx + dy * dy);
	return { c.x + dx / d * r, c.y + dy / d * r };
}

// Point where the segment from 'c' (a point on the bar axis) towards 'toward' leaves the bar
static Pt ClipBar(const TransitionView& t, Pt c, Pt toward)
{
	double hw = BAR_W / 2 + 3;
	double top = t.y - t.height / 2 - 3, bottom = t.y + t.height / 2 + 3;
	double dx = toward.x - c.x, dy = toward.y - c.y;
	double sx = dx != 0 ? hw / std::fabs(dx) : 1e9;
	double sy = dy > 0 ? (bottom - c.y) / dy : dy < 0 ? (top - c.y) / dy : 1e9;
	double s = sx < sy ? sx : sy;
	return { c.x + dx * s, c.y + dy * s };
}

static void Tokens(std::string& out, const PlaceView& p, int n)
{
	if (n <= 0) return;
	const double r = 7;
	if (n == 1)
		out += Fmt("<circle cx='%.1f' cy='%.1f' r='%.1f' fill='%s'/>", p.x, p.y, r + 1, TOKEN);
	else if (n <= 4)
	{
		static const Pt offs[5][4] = { {}, {}, { {-8,0},{8,0} }, { {0,-8},{-8,6},{8,6} }, { {-8,-8},{8,-8},{-8,8},{8,8} } };
		for (int i = 0; i < n; i++)
			out += Fmt("<circle cx='%.1f' cy='%.1f' r='%.1f' fill='%s'/>", p.x + offs[n][i].x, p.y + offs[n][i].y, r - 1, TOKEN);
	}
	else
		out += Fmt("<text x='%.1f' y='%.1f' font-size='20' font-weight='700' text-anchor='middle' fill='%s'>%d</text>", p.x, p.y + 7, TOKEN, n);
}

static void WriteSvg(const Net& net, const std::string& dir)
{
	const int n = (int)net.frames.size();
	const double total = n * net.frameSeconds;
	const double cut = 100.0 / n;

	std::string s;
	s += Fmt("<svg xmlns='http://www.w3.org/2000/svg' width='%.0f' height='%.0f' viewBox='0 0 %.0f %.0f' "
		"font-family=\"'Segoe UI', Roboto, Helvetica, Arial, sans-serif\">\n", net.width, net.height, net.width, net.height);
	s += "<style>\n";
	s += Fmt(".f{opacity:0;animation:show %.2fs step-end infinite}\n", total);
	s += ".f0{opacity:1}\n";
	s += Fmt("@keyframes show{0%%{opacity:1}%.4f%%{opacity:0}100%%{opacity:0}}\n", cut);
	s += ".mono{font-family:Consolas,'Courier New',monospace}\n";
	s += "</style>\n";
	s += "<defs>";
	s += Fmt("<marker id='arrow' viewBox='0 0 10 10' refX='9' refY='5' markerWidth='7' markerHeight='7' orient='auto-start-reverse'>"
		"<path d='M0 0L10 5L0 10z' fill='%s'/></marker>", ARC);
	s += Fmt("<pattern id='grid' width='32' height='32' patternUnits='userSpaceOnUse'><path d='M32 0H0V32' fill='none' stroke='%s' stroke-opacity='0.04'/></pattern>", GRID);
	s += "</defs>\n";
	s += Fmt("<rect width='%.0f' height='%.0f' rx='16' fill='%s'/>", net.width, net.height, BG);
	s += Fmt("<rect width='%.0f' height='%.0f' rx='16' fill='url(#grid)'/>\n", net.width, net.height);

	// Arcs
	for (const ArcView& a : net.arcs)
	{
		const PlaceView& p = net.places[a.place];
		const TransitionView& t = net.transitions[a.transition];
		std::vector<Pt> pts;
		Pt pc{ p.x, p.y }, tc{ t.x, t.y };
		// A place level with a tall bar gets a horizontal arc
		if (a.via.empty() && std::fabs(p.y - t.y) < t.height / 2 - 4) tc.y = p.y;
		if (a.fromPlace)
		{
			Pt first = a.via.empty() ? tc : a.via.front();
			Pt last = a.via.empty() ? pc : a.via.back();
			pts.push_back(ClipCircle(pc, first, R));
			for (auto v : a.via) pts.push_back(v);
			pts.push_back(ClipBar(t, tc, last));
		}
		else
		{
			Pt first = a.via.empty() ? pc : a.via.front();
			Pt last = a.via.empty() ? tc : a.via.back();
			pts.push_back(ClipBar(t, tc, first));
			for (auto v : a.via) pts.push_back(v);
			pts.push_back(ClipCircle(pc, last, R + 2));
		}
		s += "<polyline points='";
		for (auto& q : pts) s += Fmt("%.1f,%.1f ", q.x, q.y);
		s += Fmt("' fill='none' stroke='%s' stroke-width='2' stroke-linejoin='round' marker-end='url(#arrow)'/>\n", ARC);
	}

	// Places
	for (const PlaceView& p : net.places)
	{
		const char* c = p.color ? p.color : PLACE;
		s += Fmt("<circle cx='%.1f' cy='%.1f' r='%.1f' fill='#111c30' stroke='%s' stroke-width='2.5'/>", p.x, p.y, R, c);
		s += Fmt("<text x='%.1f' y='%.1f' font-size='15' text-anchor='middle' fill='%s'>%s</text>\n", p.x, p.y - R - 10, TEXT, p.label);
	}

	// Transitions
	for (const TransitionView& t : net.transitions)
	{
		s += Fmt("<rect x='%.1f' y='%.1f' width='%.1f' height='%.1f' rx='2' fill='%s'/>", t.x - BAR_W / 2, t.y - t.height / 2, BAR_W, t.height, MUTED);
		s += Fmt("<text x='%.1f' y='%.1f' font-size='14' font-weight='600' text-anchor='middle' fill='%s' class='mono'>%s</text>", t.x + t.labelDx, t.y - t.height / 2 - 9, MUTED, t.label);
		if (t.note)
			s += Fmt("<text x='%.1f' y='%.1f' font-size='12' text-anchor='middle' fill='%s' class='mono'>%s</text>", t.x, t.y + t.height / 2 + 18 + t.noteDy, MUTED, Escape(t.note).c_str());
		s += "\n";
	}

	for (const std::string& e : net.extras) s += e + "\n";

	// Frames
	for (int k = 0; k < n; k++)
	{
		const Frame& f = net.frames[k];
		double delay = std::fmod(total - k * net.frameSeconds, total);
		s += Fmt("<g class='f%s' style='animation-delay:-%.2fs'>", k == 0 ? " f0" : "", delay);

		for (size_t t = 0; t < net.transitions.size(); t++)
		{
			if (!(f.fired & (1u << t))) continue;
			const TransitionView& tv = net.transitions[t];
			s += Fmt("<rect x='%.1f' y='%.1f' width='%.1f' height='%.1f' rx='4' fill='%s' fill-opacity='0.25'/>",
				tv.x - BAR_W / 2 - 6, tv.y - tv.height / 2 - 6, BAR_W + 12, tv.height + 12, FIRE);
			s += Fmt("<rect x='%.1f' y='%.1f' width='%.1f' height='%.1f' rx='2' fill='%s'/>", tv.x - BAR_W / 2, tv.y - tv.height / 2, BAR_W, tv.height, FIRE);
		}
		for (size_t p = 0; p < net.places.size(); p++)
		{
			const PlaceView& pv = net.places[p];
			if (f.marks[p] > 0 && pv.color)   // coloured places "light up" when marked
				s += Fmt("<circle cx='%.1f' cy='%.1f' r='%.1f' fill='%s' fill-opacity='0.28'/>", pv.x, pv.y, R - 1.5, pv.color);
			Tokens(s, pv, f.marks[p]);
		}
		s += Fmt("<text x='%.1f' y='%.1f' font-size='17' text-anchor='middle' fill='%s'>%s</text>",
			net.width / 2, net.height - 24, TEXT, Escape(f.caption).c_str());
		s += "</g>\n";
	}

	s += "</svg>\n";

	std::string path = dir + "/" + net.file;
	FILE* fp = std::fopen(path.c_str(), "wb");
	if (!fp) { std::printf("cannot write %s\n", path.c_str()); return; }
	std::fwrite(s.data(), 1, s.size(), fp);
	std::fclose(fp);
	std::printf("  -> %s (%d frames)\n\n", path.c_str(), n);
}

// --------------------------------------------------------------------------
// Nets (one per example)
// --------------------------------------------------------------------------

// Firing rule: a transition needs a mark in every input place AND its condition
static void HowItWorks(const std::string& dir)
{
	std::printf("how_it_works.svg\n");
	now = 0; stateStart = 0;

	static const uint8_t in[] = { 0, 1 };
	static const uint8_t out[] = { 2 };
	static bool condition = false;

	PetriNet net(3, 1);
	Net v;
	v.file = "how_it_works.svg";
	v.width = 760; v.height = 300; v.frameSeconds = 1.6;
	v.places = { { "input 0", 140, 95, nullptr }, { "input 1", 140, 205, nullptr }, { "output", 560, 150, nullptr } };
	v.transitions = { { "T0", 350, 150, 70, "condition()", 0 } };
	AddTransition(v, net, 0, in, 2, out, 1, []() { return condition; }, Fired<0>);

	net.SetMarkup(0, 1);
	Record(v, net, "Input 0 has a mark, input 1 does not: T0 cannot fire");
	condition = true;
	Step(v, net, 0, 0, "Still nothing: every input place needs a mark");
	condition = false;
	net.SetMarkup(1, 1);
	Step(v, net, 0, 0, "Both inputs marked: T0 is enabled, but condition() is false");
	condition = true;
	Step(v, net, 0, 0, "condition() is true: T0 fires, moves the marks and calls action()");
	condition = false;
	Step(v, net, 0, 0, "Done. T0 needs new marks in both inputs to fire again");

	WriteSvg(v, dir);
}

static void Blink(const std::string& dir)
{
	std::printf("blink.svg\n");
	now = 0; stateStart = 0;

	enum { On, Off };
	static const uint8_t on[] = { On };
	static const uint8_t off[] = { Off };

	PetriNet net(2, 2);
	Net v;
	v.file = "blink.svg";
	v.width = 640; v.height = 310; v.frameSeconds = 0.5;
	v.places = { { "On", 170, 100, "#facc15" }, { "Off", 470, 100, nullptr } };
	v.transitions = {
		{ "TurnOff", 320, 100, 44, "500 ms", 0 },
		{ "TurnOn", 320, 200, 44, "500 ms", 0 } };
	AddTransition(v, net, 0, on, 1, off, 1, []() { return elapsed(500); }, Fired<0>);
	AddTransition(v, net, 1, off, 1, on, 1, []() { return elapsed(500); }, Fired<1>);
	Via(v, true, Off, 1, { { 470, 200 } });
	Via(v, false, On, 1, { { 170, 200 } });

	net.SetMarkup(On, 1);
	Record(v, net, "LED on");
	Step(v, net, 500, 0, "500 ms later: TurnOff fires");
	Step(v, net, 500, 0, "500 ms later: TurnOn fires");
	Step(v, net, 500, 0, "TurnOff");
	Step(v, net, 500, 0, "TurnOn");
	Step(v, net, 500, 0, "TurnOff");
	WriteSvg(v, dir);
}

static void TrafficLight(const std::string& dir)
{
	std::printf("traffic_light.svg\n");
	now = 0; stateStart = 0;

	enum { Green, Yellow, Red, Request };
	static const uint8_t greenAndRequest[] = { Green, Request };
	static const uint8_t yellow[] = { Yellow };
	static const uint8_t red[] = { Red };
	static const uint8_t green[] = { Green };

	PetriNet net(4, 3);
	Net v;
	v.file = "traffic_light.svg";
	v.width = 980; v.height = 360; v.frameSeconds = 0.9;
	v.places = {
		{ "Green", 130, 170, "#4ade80" },
		{ "Yellow", 450, 170, "#facc15" },
		{ "Red", 770, 170, "#f87171" },
		{ "Request", 290, 62, "#c084fc" } };
	v.transitions = {
		{ "T0", 290, 170, 44, "(no condition)", 0, 20 },
		{ "T1", 610, 170, 44, "2 s", 0 },
		{ "T2", 900, 170, 44, "5 s", 0 } };
	AddTransition(v, net, 0, greenAndRequest, 2, yellow, 1, nullptr, Fired<0>);
	AddTransition(v, net, 1, yellow, 1, red, 1, []() { return elapsed(2000); }, Fired<1>);
	AddTransition(v, net, 2, red, 1, green, 1, []() { return elapsed(5000); }, Fired<2>);
	Via(v, false, Green, 2, { { 940, 170 }, { 940, 270 }, { 130, 270 } });
	v.extras.push_back(Fmt("<text x='395' y='66' font-size='13' fill='%s'>&#8592; button press</text>", MUTED));

	auto press = [&]() { net.SetMarkup(Request, 1); };

	net.SetMarkup(Green, 1);
	Record(v, net, "Green. Waiting for a pedestrian");
	Step(v, net, 1000, 0, "Green. Waiting for a pedestrian");
	press();
	Record(v, net, "Button pressed: loop() puts a mark in Request");
	Step(v, net, 0, 0, "Green + Request are both marked: T0 fires");
	Step(v, net, 1000, 0, "Yellow for 2 s");
	Step(v, net, 1000, 0, "T1 fires: red, pedestrians cross");
	Step(v, net, 1000, 0, "Red for 5 s");
	Step(v, net, 1000, 0, "Red for 5 s");
	press();
	Record(v, net, "Pressed again while red: the request is remembered");
	Step(v, net, 1000, 0, "Red for 5 s");
	Step(v, net, 1000, 0, "Red for 5 s");
	Step(v, net, 1000, 0, "T2 fires: back to green");
	Step(v, net, 0, 0, "The pending request fires T0 again");
	Step(v, net, 1000, 0, "Yellow for 2 s");
	Step(v, net, 1000, 0, "T1 fires: red");
	for (int i = 0; i < 4; i++) Step(v, net, 1000, 0, "Red for 5 s");
	Step(v, net, 1000, 0, "T2 fires: green, no requests left");
	Step(v, net, 1000, 0, "Green. Waiting for a pedestrian");

	WriteSvg(v, dir);
}

static void Synchronization(const std::string& dir)
{
	std::printf("synchronization.svg\n");
	now = 0; stateStart = 0;

	enum { SA0, SA1, SA2, SA3, SB0, SB1, SB2, SB3 };
	static const uint8_t t0In[] = { SA0, SB0 }; static const uint8_t t0Out[] = { SA1, SB1 };
	static const uint8_t t1In[] = { SA1 };      static const uint8_t t1Out[] = { SA2 };
	static const uint8_t t2In[] = { SA2, SB2 }; static const uint8_t t2Out[] = { SA3, SB3 };
	static const uint8_t t3In[] = { SA3 };      static const uint8_t t3Out[] = { SA0 };
	static const uint8_t t4In[] = { SB1 };      static const uint8_t t4Out[] = { SB2 };
	static const uint8_t t5In[] = { SB3 };      static const uint8_t t5Out[] = { SB0 };
	static const uint8_t t6In[] = { SB2 };      static const uint8_t t6Out[] = { SB1 };

	static unsigned long timerStart = 0;
	static bool timerOn = false;

	PetriNet net(8, 7);
	Net v;
	v.file = "synchronization.svg";
	v.width = 1000; v.height = 520; v.frameSeconds = 1.3;
	const double ya = 130, yb = 290;
	v.places = {
		{ "SA0", 100, ya, nullptr }, { "SA1", 320, ya, nullptr }, { "SA2", 560, ya, nullptr }, { "SA3", 780, ya, nullptr },
		{ "SB0", 100, yb, nullptr }, { "SB1", 320, yb, nullptr }, { "SB2", 560, yb, nullptr }, { "SB3", 780, yb, nullptr } };
	v.transitions = {
		{ "T0", 210, (ya + yb) / 2, yb - ya + 40, "A or B", 0 },
		{ "T1", 440, ya, 44, "A", 0 },
		{ "T2", 670, (ya + yb) / 2, yb - ya + 40, "A or B", 0 },
		{ "T3", 900, ya, 44, "A", 0 },
		{ "T4", 440, yb, 44, "B", 0 },
		{ "T5", 900, yb, 44, "B", 0 },
		{ "T6", 440, 390, 44, "5 s timeout", -0 } };

	AddTransition(v, net, 0, t0In, 2, t0Out, 2, []() { return event != 0; }, Fired<0>);
	AddTransition(v, net, 1, t1In, 1, t1Out, 1, []() { return event == 'A'; }, Fired<1>);
	AddTransition(v, net, 2, t2In, 2, t2Out, 2, []() { return event != 0; }, []() { Fired<2>(); timerOn = false; });
	AddTransition(v, net, 3, t3In, 1, t3Out, 1, []() { return event == 'A'; }, Fired<3>);
	AddTransition(v, net, 4, t4In, 1, t4Out, 1, []() { return event == 'B'; }, []() { Fired<4>(); timerOn = true; timerStart = now; });
	AddTransition(v, net, 5, t5In, 1, t5Out, 1, []() { return event == 'B'; }, Fired<5>);
	AddTransition(v, net, 6, t6In, 1, t6Out, 1, []() { return timerOn && now - timerStart >= 5000; }, []() { Fired<6>(); timerOn = false; });

	// Return arcs
	Via(v, false, SA0, 3, { { 950, ya }, { 950, 50 }, { 100, 50 } });
	Via(v, false, SB0, 5, { { 950, yb }, { 950, 460 }, { 100, 460 } });
	Via(v, true, SB2, 6, { { 560, 390 } });
	Via(v, false, SB1, 6, { { 320, 390 } });

	v.extras.push_back(Fmt("<text x='24' y='%.0f' font-size='14' font-weight='600' fill='%s' transform='rotate(-90 24 %.0f)' text-anchor='middle'>Station A</text>", ya, MUTED, ya));
	v.extras.push_back(Fmt("<text x='24' y='%.0f' font-size='14' font-weight='600' fill='%s' transform='rotate(-90 24 %.0f)' text-anchor='middle'>Station B</text>", yb, MUTED, yb));

	net.SetMarkup(SA0, 1);
	net.SetMarkup(SB0, 1);
	Record(v, net, "Both stations at the start");
	Step(v, net, 1000, 'B', "Event B: T0 fires, both stations start together");
	Step(v, net, 1000, 'A', "Event A: station A moves on (T1)");
	Step(v, net, 1000, 0, "Station A waits at T2 for station B");
	Step(v, net, 1000, 'B', "Event B: station B moves on (T4), its 5 s timer starts");
	Step(v, net, 1000, 'A', "Event A: both are ready, T2 fires");
	Step(v, net, 1000, 'A', "Event A: station A goes back to the start (T3)");
	Step(v, net, 1000, 'B', "Event B: station B goes back to the start (T5)");
	Step(v, net, 1000, 'B', "Event B: T0 fires again");
	Step(v, net, 1000, 'B', "Event B: station B moves on (T4)");
	Step(v, net, 2500, 0, "Station B waits for A...");
	Step(v, net, 2500, 0, "No A within 5 s: timeout, B goes back (T6)");
	Step(v, net, 1000, 'B', "Event B: B tries again (T4)");
	Step(v, net, 1000, 'A', "Event A: A moves on (T1)");
	Step(v, net, 1000, 'A', "Event A: both ready, T2 fires");
	Step(v, net, 1000, 'A', "Event A: T3");
	Step(v, net, 1000, 'B', "Event B: T5, both back at the start");

	WriteSvg(v, dir);
}

int main(int argc, char** argv)
{
	std::string dir = argc > 1 ? argv[1] : ".";
	HowItWorks(dir);
	Blink(dir);
	TrafficLight(dir);
	Synchronization(dir);
	return 0;
}
