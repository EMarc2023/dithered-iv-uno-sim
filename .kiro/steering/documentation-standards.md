---
inclusion: always
---

# Documentation Standards — Dithered IV

1. Purpose

These standards govern the creation, maintenance and refinement of documentation throughout the Dithered IV repository.

Documentation must be technically accurate, accessible, reproducible, evidence-based and professionally presented.

2. Audience

For the main `README.md`, the overview, objective, and success criteria should be for a general audience, namely:

- General technical readers without specialist backgrounds in physics, electrical engineering or computer engineering.

However, for the remainder of the main `README.md` and the all other documentation parts, especially the folder specific ones, the documentation must be precise and cater for the following technical audience, namely:

- Engineers and technically experienced readers who require implementation details, verification evidence and reproducibility.

In any case, you must define all abbreviations and introduce technical terminology in accessible language before using it extensively.

3. Technical accuracy

- Never invent technical claims, experimental results, test outcomes or implementation details.

- Distinguish verified implementation from simulation, modelling and proposed future work.

- Do not describe numerical simulations as physical measurements.

- Do not claim physical hardware validation unless evidence exists.

- Preserve the distinction between the physical DS18B20 firmware and the modelled NTC/ADC/dithering experiments.

- Report unresolved technical issues honestly.

4. Source quality and referencing

- Use authoritative primary sources:

    - Manufacturer datasheets.

    - Official hardware documentation and schematics.

    - Official processor and instruction-set documentation.

    - Peer-reviewed technical literature.

    - Authoritative technical publications.

- Use consistent IEEE numerical referencing conventions.

    - Cite sources immediately after relevant claims as in-text citations.

    - Number references in order of first appearance.

    - Reuse reference numbers for repeated citations.

    - Provide complete bibliographic information at the end of each documentation file.

    - Include direct source URLs and access dates where appropriate.

    - Verify source titles, revisions, document numbers and publication dates.

    - Never fabricate bibliographic information or citations.

5. Documentation accessibility

- Use descriptive headings and logical section ordering.

- Prefer concise, informative paragraphs.

- Use tables for comparisons and verification matrices where appropriate.

- Explain technical acronyms on first use.

- Provide links to detailed documentation rather than duplicating large amounts of content.

- Ensure a new reader can understand where to start and how to navigate the project.

6. Reproducibility

Documentation must accurately explain:

- Required development tools and dependencies.

- Supported environments.

- Installation and setup procedures.

- Build and test commands.

- Simulation execution and output locations.

- Expected results and verification procedures.

- Known setup limitations and troubleshooting.

- Derive dependency information from actual source files, Makefiles, scripts and CI workflows.

7. Project scope

Maintain two clearly separated technical paths:

- Physical firmware

    - Arduino Uno.

    - ATmega328P.

    - DS18B20 digital temperature sensor.

    - I2C LCD.

    - Actual firmware implementation.

- Modelled experimental work

    - NTC thermistor model.

    - ADC quantisation.

    - Dither generation and oversampling.

    - Numerical temperature estimation.

    - AVR Assembly routines.

    - simavr-based verification.

- Do not imply that the modelled NTC circuit or dithering implementation has been physically constructed or experimentally calibrated.

8. Change control

When performing documentation-only tasks:

- Do not modify C++, AVR Assembly or Python implementation files.

- Do not modify tests, Makefiles, build scripts or CI workflows.

- Do not introduce features or dependencies.

- Preserve existing useful documentation and Kiro specifications.

- Report implementation inconsistencies separately instead of silently changing code.

9. Quality assurance

Before completing documentation changes:

- Verify citations and reference numbering.

- Verify external URLs and source details.

- Check installation commands against actual project configuration.

- Check consistency across README, specifications and technical documentation.

- Inspect the complete Git diff.

- Report unverified claims and outstanding work.

In any case, technical accuracy takes precedence over cosmetic polish or unnecessary verbosity.
