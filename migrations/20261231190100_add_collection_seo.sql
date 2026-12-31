ALTER TABLE collection
    ADD COLUMN meta_title    TEXT NOT NULL DEFAULT '',
    ADD COLUMN focus_keyword TEXT NOT NULL DEFAULT '';
