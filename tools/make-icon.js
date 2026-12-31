// Writes the app icon in Haiku's vector format (HVIF) as a resource file:
//
//   node tools/make-icon.js > Icon.rdef
//   node tools/make-icon.js --hvif FILE.hvif     (only the icon itself, to look at it: Haiku's "translate" makes a PNG of it)
//
// The icon is a folder with three bars of different sizes in front of it, drawn the way Haiku's own icons are: with the
// light from the upper left, a black outline and a see-through shadow to the right. The picture is 64 x 64 units.
//
// The code that writes the format is the same as in the Spyhop project. The format is described by Haiku's source,
// src/libs/icon/flat_icon.

const fs = require("fs");

// ---- The drawing ----

// A gradient goes from one point to another. Colours are #rrggbb or #rrggbbaa.
const styles = {
	shadow: "#00000066",
	outline: "#000000",
	folderBack: { from: [6, 12], to: [54, 50], stops: [[0, "#e0a558"], [255, "#a5662a"]] },
	folderFront: { from: [6, 20], to: [52, 56], stops: [[0, "#ffe9b8"], [110, "#f8c878"], [255, "#d9913f"]] },
	folderEdge: "#fff6dc",
	green: { from: [21, 0], to: [30, 0], stops: [[0, "#a6ee8e"], [255, "#2f9a35"]] },
	blue: { from: [33, 0], to: [42, 0], stops: [[0, "#a9dcff"], [255, "#1f63c8"]] },
	red: { from: [45, 0], to: [54, 0], stops: [[0, "#ffb199"], [255, "#cf3a22"]] },
	barTop: "#ffffff99"
};

const folderBack = "M5 17 C5 15 6 14 8 13.8 L21 12 C23 11.8 24 12.5 25 14 L27 16.5 L51 13.2 C53 13 54 14 54 16 L54 46 L8 52 Z";
const folderFront = "M3 26 C3 24 4 23 6 22.7 L55 17 C57 16.8 58 18 57.8 20 L55 46.5 C54.8 48.5 54 49.5 52 49.8 L10 56 "
	+ "C8 56.2 7 55 6.7 53 Z";
const smallBar = "M21 46 L30 46 L30 59 L21 59 Z";
const middleBar = "M33 37 L42 37 L42 59 L33 59 Z";
const largeBar = "M45 26 L54 26 L54 59 L45 59 Z";

// From the back to the front. "stroke" draws a line along the path instead of filling it. An outline is a stroke behind its
// object, so half of its width shows.
const shapes = [
	{ style: "shadow", path: "M22 61 L56 61 L63 54 L63 42 L56 34 L22 52 Z" },

	// The folder
	{ style: "outline", path: folderBack, stroke: 4 },
	{ style: "folderBack", path: folderBack },
	{ style: "outline", path: folderFront, stroke: 4 },
	{ style: "folderFront", path: folderFront },
	{ style: "folderEdge", path: "M4.5 25.5 C4.7 24.5 5.3 24 6.3 23.9 L55 18.2", stroke: 1 },

	// The bars
	{ style: "outline", path: smallBar, stroke: 4 },
	{ style: "outline", path: middleBar, stroke: 4 },
	{ style: "outline", path: largeBar, stroke: 4 },
	{ style: "green", path: smallBar },
	{ style: "blue", path: middleBar },
	{ style: "red", path: largeBar },
	{ style: "barTop", path: "M21 46 L30 46 L30 48 L21 48 Z" },
	{ style: "barTop", path: "M33 37 L42 37 L42 39 L33 39 Z" },
	{ style: "barTop", path: "M45 26 L54 26 L54 28 L45 28 Z" }
];

// ---- The format ----

const bytes = [];
const add = (...values) => bytes.push(...values);

// Red, green, blue and opacity
const colour = (text) => [1, 3, 5, 7].map((at) => (at < text.length ? parseInt(text.substr(at, 2), 16) : 255));

// One byte for whole numbers from -32 to 95, two bytes for everything else
function addCoordinate(value) {
	if (Math.abs(value - Math.round(value)) < 0.005 && value >= -32 && value <= 95) {
		add(Math.round(value) + 32);
		return;
	}
	const number = Math.round((value + 128) * 102) | 0x8000;
	add(number >> 8, number & 0xff);
}

// 1 bit sign, 6 bits exponent, 17 bits fraction
function addFloat(value) {
	if (value === 0) {
		add(0, 0, 0);
		return;
	}
	const size = Math.abs(value);
	const exponent = Math.floor(Math.log2(size));
	const fraction = Math.floor((size / 2 ** exponent - 1) * 2 ** 17);
	const number = ((value < 0 ? 1 : 0) << 23) | ((exponent + 32) << 17) | fraction;
	add((number >> 16) & 0xff, (number >> 8) & 0xff, number & 0xff);
}

add(0x6e, 0x63, 0x69, 0x66);

// Styles
const styleNames = Object.keys(styles);
add(styleNames.length);
for (const name of styleNames) {
	const style = styles[name];
	if (typeof style === "string") {
		// 1: a colour with opacity, 3: one without
		const [red, green, blue, opacity] = colour(style);
		if (opacity < 255)
			add(1, red, green, blue, opacity);
		else
			add(3, red, green, blue);
		continue;
	}

	// 2: a linear gradient. It runs from x = -64 to x = 64; the matrix turns it and puts it in its place.
	const { from, to, stops } = style;
	const x = (to[0] - from[0]) / 128;
	const y = (to[1] - from[1]) / 128;
	add(2, 0, 0x02 | 0x04, stops.length);
	[x, y, -y, x, (from[0] + to[0]) / 2, (from[1] + to[1]) / 2].forEach(addFloat);
	for (const [offset, text] of stops)
		add(offset, ...colour(text).slice(0, 3));
}

// Paths: curves, each point with the control points before and after it. A path that several shapes use is stored once.
const pathKey = (shape) => shape.path;
const pathKeys = [...new Set(shapes.map(pathKey))];
add(pathKeys.length);
for (const key of pathKeys) {
	const path = key;
	const points = [];
	for (const [, command, text] of path.matchAll(/([MLC])([^MLCZ]*)/g)) {
		const numbers = text.trim().split(/[ ,]+/).map((number) =>
			Number(number));
		const last = points[points.length - 1];
		const [x, y] = numbers.slice(-2);
		if (command === "C") {
			last.out = [numbers[0], numbers[1]];
			points.push({ at: [x, y], in: [numbers[2], numbers[3]], out: [x, y] });
		} else {
			points.push({ at: [x, y], in: [x, y], out: [x, y] });
		}
	}

	// In a closed path the last point is the first one again
	const isClosed = path.trim().endsWith("Z");
	const last = points[points.length - 1];
	if (isClosed && Math.hypot(last.at[0] - points[0].at[0], last.at[1] - points[0].at[1]) < 0.01) {
		points[0].in = last.in;
		points.pop();
	}
	add(isClosed ? 0x02 : 0, points.length);
	for (const point of points)
		[...point.at, ...point.in, ...point.out].forEach(addCoordinate);
}

// Shapes: one path each, and for a line its width, with round corners and flat ends
add(shapes.length);
for (const shape of shapes) {
	add(10, styleNames.indexOf(shape.style), 1, pathKeys.indexOf(pathKey(shape)));
	if (shape.stroke)
		add(0x10, 1, 23, shape.stroke + 128, 2, 4);
	else
		add(0);
}

// ---- The output ----

if (process.argv[2] === "--hvif") {
	fs.writeFileSync(process.argv[3], Buffer.from(bytes));
} else {
	const hex = bytes.map((byte) => byte.toString(16).toUpperCase().padStart(2, "0")).join("");
	console.log("// Made by tools/make-icon.js. Do not edit.\n");
	console.log("resource vector_icon array {");
	for (const line of hex.match(/.{1,72}/g))
		console.log(`\t$"${line}"`);
	console.log("};");
}
