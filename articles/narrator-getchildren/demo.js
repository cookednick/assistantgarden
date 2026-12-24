(() => {
	const sounds = {{sounds}};
	const text = "big old cat", field = document.getElementById("field"), recap = document.getElementById("recap"), n = text.length;
	const letters = { " ": "space" };
	let caret = n, anchor = n, playing = null;
	const isNull = () => document.getElementById("give-null").checked;

	for (let i = 0; i <= n; i++) {
		const s = document.createElement("span");
		s.textContent = i < n ? text[i] : "";
		s.setAttribute("aria-hidden", "true");
		s.addEventListener("click", () => go(i, null));
		field.append(s);
	}
	const letter = [...field.children], box = document.createElement("span");
	box.className = "box";
	box.setAttribute("aria-hidden", "true");
	field.append(box);

	function draw(from, to) {
		const lo = Math.min(caret, anchor), hi = Math.max(caret, anchor);
		letter.forEach((s, i) => {
			s.classList.toggle("caret", i === caret);
			s.classList.toggle("chosen", i >= lo && i < hi);
		});
		const reads = !isNull() && from !== undefined; // the box that Narrator draws around what it says
		box.style.display = reads ? "block" : "none";
		if (!reads) return;
		const a = letter[from], b = letter[Math.max(to, from + 1) - 1];
		box.style.left = a.offsetLeft + "px", box.style.top = a.offsetTop + "px";
		box.style.width = b.offsetLeft + b.offsetWidth - a.offsetLeft + "px", box.style.height = a.offsetHeight + "px";
	}

	function hear(key, words, sound) {
		if (playing) playing.pause();
		playing = null;
		if (sounds[sound]) { playing = new Audio("data:audio/mpeg;base64," + sounds[sound]); playing.play().catch(() => {}); }
		const p = document.createElement("p");
		p.textContent = words || "(nothing after " + key + ")";
		if (!words) p.className = "silent";
		recap.append(p);
		recap.scrollTop = recap.scrollHeight;
	}

	// The places and the words are the ones of the C++ field, written down in evidence/labels.json.
	const start = at => { while (at > 0 && text[at - 1] === " ") at--; while (at > 0 && text[at - 1] !== " ") at--; return at; };
	const end = at => { while (at < n && text[at] !== " ") at++; while (at < n && text[at] === " ") at++; return at; };
	const word = at => { const a = start(Math.min(at, n - 1) + 1); return [a, text.slice(a, end(a)).trim()]; };

	function go(to, key, byWord) {
		if (to === caret && caret === anchor) return; // the caret has not moved, and there is no event
		caret = anchor = to;
		if (!key) { draw(); return; }
		if (byWord) { const [a, w] = word(to); draw(a, a + w.length); isNull() ? hear(key) : hear(key, w, "word-" + w); return; }
		draw(to, to + 1);
		if (isNull()) hear(key);
		else if (to === n) hear(key, "new line", "new-line");
		else hear(key, letters[text[to]] || text[to], letters[text[to]] || text[to]);
	}

	const keys = {
		left: () => go(Math.max((caret === anchor ? caret : Math.min(caret, anchor) + 1) - 1, 0), "Left"),
		right: () => go(Math.min(caret + 1, n), "Right"),
		"word-left": () => go(start(caret), "Ctrl+Left", true),
		"word-right": () => go(end(caret), "Ctrl+Right", true),
		home: () => go(0, "Home"),
		end: () => go(n, "End"),
		all: () => { anchor = 0; caret = n; draw(0, n); isNull() ? hear("Ctrl+A", "a", "key-a") : hear("Ctrl+A", "a, big old cat selected", "all-selected"); },
	};
	document.querySelectorAll(".keys button").forEach(b => b.addEventListener("click", () => keys[b.value]()));
	document.querySelectorAll(".try input").forEach(i => i.addEventListener("change", () => draw()));
	field.addEventListener("keydown", e => {
		const c = e.ctrlKey || e.metaKey || e.altKey;
		const k = { ArrowLeft: c ? "word-left" : "left", ArrowRight: c ? "word-right" : "right", Home: "home", End: "end" }[e.key] || (c && e.key.toLowerCase() === "a" ? "all" : null);
		if (k) { e.preventDefault(); keys[k](); }
	});
	draw();
})();
