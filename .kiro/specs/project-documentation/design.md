Design — Project Documentation

1. Documentation architecture

The root README is the primary entry point.

It should guide readers through the following narrative:

Understand → Evaluate → Explore → Reproduce → Reflect.

Detailed technical information should remain in appropriate supporting documents, with links from the README.

2. Root README structure

Use this preferred section sequence:

- Project title.

- Exactly 50-word non-specialist overview.

- Project objectives and engineering question.

- Success criteria.

- How the project meets its success criteria.

- Key results and visualisations.

- System architecture.

- Physical firmware path.

- Modelled NTC/ADC/dithering path.

- Technical methodology and assumptions.

- Repository structure.

- Getting Started.

- Prerequisites and dependencies.

- Installation and setup.

- Build and testing instructions.

- Limitations and outstanding validation.

- Future work and outlook.

- Summary and concluding remarks.

- References.

- License.

Include graphical plots when logically appropriate.

Adapt section boundaries where necessary to avoid repetition, but preserve the logical progression.

3. Results presentation

Make the project's results visible early in the README.

Prioritise existing plots, including:

- Modelled temperature estimation around 25°C.

- Modelled temperature estimation around 85°C.

- RMS error comparison.

The reported 100°C modelled RMS results are:

- No dither: 0.1622°C.

- Dither with 64-sample averaging: 0.0338°C.

Present these as simulated results under idealised model assumptions, not physical calibration measurements.

Reuse existing plot assets rather than generating unnecessary duplicates.

4. Success criteria verification matrix

Use a table with columns such as:

| Criterion | Implementation/evidence | Verification method | Status | Limitations |

Only assign a completed status where evidence exists.

5. Technical architecture

Explain the two implementation paths independently.

Physical firmware path

Describe:

- Arduino Uno and ATmega328P.

- DS18B20 temperature sensing.

- I2C LCD.

- Firmware implementation.

- Host-side testing.

- Outstanding physical validation, if applicable.

Modelled experimental path

Describe:

- NTC thermistor model.

- ADC quantisation model.

- Dither generation.

- Oversampling and averaging.

- C++ reference models.

- AVR Assembly routines.

- simavr harnesses.

- Numerical simulation outputs.

Explain the relationship between the C++ reference implementations and Assembly verification without overstating what simavr validates.

6. Getting Started architecture

Organise the guide into:

6.1 Supported environment

Document only environments supported by evidence.

6.2 Prerequisites

Identify compiler, build tools, AVR toolchain, simulator, Python and other dependencies actually required.

6.3 Installation

Provide verified installation commands for the supported environment, including Ubuntu where applicable.

6.4 Clone and initialise

Provide the Git clone command and project setup instructions.

6.5 First-run workflow

Show the recommended sequence of diagnostic, setup and test commands.

6.6 Individual workflows

Separate instructions for C++, simulations, Python, AVR Assembly and firmware.

6.7 Expected outputs

Explain expected test results and generated artefacts.

6.8 Troubleshooting

Include concise guidance for likely dependency and environment problems.

Avoid requiring users to install optional tools when they only want to run a subset of the project.

7. Dependency classification

Classify dependencies by workflow.
Workflow	Dependency categories
C++	Compiler, build tools
Numerical simulations	Required simulation toolchain
Python	Python and project packages
AVR Assembly	AVR GCC, Binutils, simavr and required headers
Firmware	Arduino toolchain and required libraries
Code quality	Static analysis and formatting tools

Populate actual package names and versions only after repository inspection.

Cross-check dependency requirements against Makefiles, scripts and CI.

8. Reference design

Use IEEE numerical referencing conventions.

Maintain a coherent numbered reference list.

Prioritise manufacturer datasheets and official documentation.

Include source URLs, document numbers, revisions and access dates where verifiable.

Avoid unnecessary duplication of references across files.

9. Kiro documentation

Update .kiro/README.md where appropriate to explain:

- How Kiro contributed to the project.

- Specification and steering organisation.

- Hooks and scripts.

- Verification workflow.

- Retrospective creation of Kiro artefacts, where applicable.

Preserve accurate historical descriptions. Do not imply that retrospective artefacts were used to drive earlier implementation work.

10. Presentation principles

- Use concise technical prose.

- Prefer tables for structured comparisons.

- Keep headings descriptive.

- Link to supporting documentation.

- Avoid redundant explanations.

- Keep the README accessible without sacrificing technical detail.

The README should provide a clear overview, while supporting documents provide depth.
