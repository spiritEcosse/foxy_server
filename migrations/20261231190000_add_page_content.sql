ALTER TABLE page
    ADD COLUMN template      TEXT    NOT NULL DEFAULT 'standard' CHECK (template IN ('standard', 'policy', 'about')),
    ADD COLUMN eyebrow       TEXT    NOT NULL DEFAULT '',
    ADD COLUMN intro         TEXT    NOT NULL DEFAULT '',
    ADD COLUMN sections      JSONB   NOT NULL DEFAULT '[]' CHECK (jsonb_typeof(sections) = 'array'),
    ADD COLUMN pull_quote    TEXT    NOT NULL DEFAULT '',
    ADD COLUMN in_footer     BOOLEAN NOT NULL DEFAULT false,
    ADD COLUMN nav_label     TEXT    NOT NULL DEFAULT '',
    ADD COLUMN meta_title    TEXT    NOT NULL DEFAULT '',
    ADD COLUMN focus_keyword TEXT    NOT NULL DEFAULT '',
    ALTER COLUMN description SET DEFAULT '',
    ALTER COLUMN meta_description SET DEFAULT '',
    ALTER COLUMN canonical_url DROP NOT NULL;
