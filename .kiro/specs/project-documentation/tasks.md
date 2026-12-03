Tasks — Project Documentation

Phase 1: Repository audit

- Inspect existing README and technical documentation.

- Inspect `.kiro/steering/`, `.kiro/specs/`, hooks and scripts.

- Inspect source files and project directory structure.

- Inspect Makefiles and build scripts.

- Inspect Python dependency manifests and imports.

- Inspect GitHub Actions workflows.

- Identify all chips, components and technical subjects requiring references.

- Identify existing documentation gaps and inconsistencies.

- Produce an audit report before making changes.

Phase 2: Technical source research

- Identify the official ATmega328P datasheet.

- Identify official Arduino Uno documentation and schematic.

- Identify the official DS18B20 datasheet.

- Identify AVR instruction-set documentation.

- Identify relevant ADC and quantisation references.

- Identify authoritative dithering and oversampling references.

- Identify relevant NTC thermistor model references.

- Verify source titles, document numbers, revisions and URLs.

- Record unverified sources for human review.

Phase 3: README restructuring

- Update the README title and introduction.

- Write and verify the exactly 50-word overview.

- Document project objectives and engineering questions.

- Define objectively verifiable success criteria.

- Create a success criteria verification matrix.

- Present existing results and plots.

- Document the two separate technical implementation paths.

- Document methodology and assumptions.

- Document repository structure.

- Add limitations and future outlook.

- Add a concise project summary.

Phase 4: Getting Started and dependencies

- Identify actual mandatory and optional dependencies.

- Verify tool and package names.

- Identify supported development environments.

- Document installation instructions.

- Document repository cloning and initialisation.

- Verify diagnostic and setup commands.

- Document the first-run workflow.

- Document individual test and simulation commands.

- Document firmware compilation and upload where supported.

- Document expected outputs and generated artefact locations.

- Add relevant troubleshooting guidance.

Phase 5: IEEE referencing

- Add verified in-text numerical citations.

- Create the numbered References section.

- Check numbering follows first appearance.

- Check all citations have matching references.

- Check all references are cited.

- Verify bibliographic details and source URLs.

- Flag inaccessible or uncertain sources.

Phase 6: Kiro documentation consistency

- Update .kiro/README.md where appropriate.

- Review relevant existing specifications.

- Preserve specification IDs and structure.

- Update only relevant documentation and Kiro artefacts.

- Avoid duplicating existing specifications.

Phase 7: Final quality assurance

- Verify the 50-word overview.

- Check README section ordering and navigation.

- Check technical accuracy and implementation-path distinctions.

- Check dependency instructions against actual project configuration.

- Check installation and test commands.

- Check citations, references and URLs.

- Check Markdown links and image paths.

- Check documentation consistency.

- Inspect the complete Git diff.

- Confirm implementation files are unchanged.

- Produce a final report of changes and outstanding issues.

Change restrictions

This is a documentation-only task.

Do not modify:

- C++ implementation files.

- AVR Assembly files.

- Python implementation files.

- Test logic.

- Makefiles or build scripts.

- GitHub Actions workflows.

- Runtime dependencies.

Do not add features, modify architecture, or introduce unsupported claims.

Do not commit or push.

Final deliverables

- Updated root README.

- Updated technical documentation where required.

- Verified IEEE-style references.

- Complete Getting Started and dependency guide.

- Updated .kiro/README.md where appropriate.

- Documentation consistency report.

- Source verification report.

- Final list of modified files.

- List of claims requiring human verification.

- Confirmation that implementation files remain unchanged.
