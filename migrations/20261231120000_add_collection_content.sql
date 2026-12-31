-- Content of the collection screens. All optional: an empty string means "not set".
ALTER TABLE collection
    ADD COLUMN tagline         TEXT NOT NULL DEFAULT '',
    ADD COLUMN theme_heading   TEXT NOT NULL DEFAULT '',
    ADD COLUMN theme_body      TEXT NOT NULL DEFAULT '',
    ADD COLUMN scripture_quote TEXT NOT NULL DEFAULT '',
    ADD COLUMN image           TEXT NOT NULL DEFAULT '';
