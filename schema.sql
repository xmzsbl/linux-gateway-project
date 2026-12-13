CREATE TABLE measurements (
    id INTEGER PRIMARY KEY,
    device_id INTEGER NOT NULL,
    sequence INTEGER NOT NULL,
    temperature_tenths INTEGER NOT NULL,
    status INTEGER NOT NULL CHECK (status IN (0, 1)),
    delivery_state TEXT NOT NULL DEFAULT 'pending'
        CHECK (delivery_state IN ('pending', 'confirmed'))
);

