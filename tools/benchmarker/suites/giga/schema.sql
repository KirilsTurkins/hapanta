CREATE TABLE accounts (
    id INTEGER PRIMARY KEY,
    tenant INTEGER NOT NULL,
    kind VARCHAR(8) NOT NULL CHECK (kind IN ('member','agent')),
    proof CHAR(64) NOT NULL
);
CREATE TABLE tickets (
    tenant INTEGER NOT NULL,
    id INTEGER NOT NULL,
    owner_id INTEGER NOT NULL REFERENCES accounts(id),
    agent INTEGER NOT NULL,
    priority INTEGER NOT NULL CHECK (priority BETWEEN 1 AND 5),
    title VARCHAR(60) NOT NULL,
    phase VARCHAR(8) NOT NULL CHECK (phase IN ('open','claimed','resolved')),
    revision INTEGER NOT NULL,
    PRIMARY KEY (tenant,id)
);
CREATE TABLE events (
    tenant INTEGER NOT NULL,
    op INTEGER NOT NULL,
    ticket INTEGER NOT NULL,
    actor INTEGER NOT NULL REFERENCES accounts(id),
    phase VARCHAR(8) NOT NULL,
    revision INTEGER NOT NULL,
    PRIMARY KEY (tenant,op),
    UNIQUE (tenant,ticket,revision),
    FOREIGN KEY (tenant,ticket) REFERENCES tickets(tenant,id)
);
CREATE INDEX queue ON tickets(tenant,phase);
