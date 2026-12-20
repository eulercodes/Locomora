# Data ethics and intended use

## Intended use

Locomora is research software for studying how worn sensors capture human walking, and for
generating synthetic training and test data. It is **not** a medical device and must not be
presented as one.

- It does not diagnose, treat, monitor or screen for any disease.
- Models trained with Locomora data have not been clinically validated by this project.
- In the European Union, software intended for diagnosis or monitoring of disease can fall under
  the Medical Device Regulation (MDR). Anyone building such a product from this project is
  responsible for regulatory compliance. This page is not legal advice.

## Synthetic data

All data produced by Locomora is synthetic and describes no real person. Synthetic gait data can
still mislead: results that hold on simulated bodies may not hold on real ones. State clearly when
a result comes from simulation. See [VALIDATION.md](VALIDATION.md).

## Real data

Gait recordings and health-related information about identifiable people are special-category
personal data under the GDPR and are sensitive in most jurisdictions. Gait can also identify
individuals.

If you add real recordings to a project built on Locomora:

- Get approval from a research ethics committee or institutional review board where required.
- Obtain informed consent that covers the planned use and sharing.
- Pseudonymize at the source and store the key separately.
- Share only what consent and license allow, and never commit recordings to this repository
  (the `.gitignore` blocks common dataset file types as a safety net).
- Document provenance, license and consent scope next to the data.

## Using public datasets

Check each dataset's license and terms. Cite the dataset. Do not attempt to re-identify
participants.

## Responsible claims

- Describe results as "associated with" or "consistent with", not as detection of a disease,
  unless validated on real patients with appropriate methods.
- Report failure cases and limits, not only successes.
- Be explicit about the difference between healthy volunteers with induced asymmetry and people
  with a real condition.
