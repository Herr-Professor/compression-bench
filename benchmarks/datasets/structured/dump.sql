CREATE TABLE metrics (
    id INTEGER PRIMARY KEY,
    name TEXT NOT NULL,
    value REAL NOT NULL,
    captured_at TEXT NOT NULL
);
INSERT INTO metrics (id, name, value, captured_at) VALUES
(1, 'cpu', 37.2, '2026-01-01T00:00:00Z'),
(2, 'mem', 512.0, '2026-01-01T00:00:01Z'),
(3, 'disk', 73.8, '2026-01-01T00:00:02Z');
