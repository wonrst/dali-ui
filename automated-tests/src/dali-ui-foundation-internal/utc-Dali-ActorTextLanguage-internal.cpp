/*
 * Copyright (c) 2026 Samsung Electronics Co., Ltd.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 */

#include <dali-ui-foundation/integration-api/input-editor-impl.h>
#include <dali-ui-foundation/integration-api/input-field-impl.h>
#include <dali-ui-foundation/integration-api/label-impl.h>
#include <dali-ui-foundation/internal/text/controller/text-controller-impl.h>
#include <dali-ui-foundation/internal/views/view/view-data-impl.h>
#include <dali-ui-foundation/public-api/views/text-controls/input-editor.h>
#include <dali-ui-foundation/public-api/views/text-controls/input-field.h>
#include <dali-ui-foundation/public-api/views/text-controls/label.h>
#include <dali-ui-test-suite-utils.h>
#include <dali/integration-api/adaptor-framework/adaptor.h>
#include <dali/integration-api/core.h>

using namespace Dali;

namespace
{
template<typename Tag, typename Tag::Type member>
struct MemberAccess
{
  friend typename Tag::Type GetMember(Tag)
  {
    return member;
  }
};

struct LabelController
{
  using Type = Ui::Text::ControllerPtr Ui::Integration::LabelImpl::*;
  friend Type                          GetMember(LabelController);
};
template struct MemberAccess<LabelController, &Ui::Integration::LabelImpl::mController>;

Ui::Text::ControllerPtr ControllerFor(Ui::Label control)
{
  return static_cast<Ui::Integration::LabelImpl&>(control.GetImplementation()).*GetMember(LabelController{});
}

struct InputFieldController
{
  using Type = Ui::Text::ControllerPtr Ui::Integration::InputFieldImpl::*;
  friend Type                          GetMember(InputFieldController);
};
template struct MemberAccess<InputFieldController, &Ui::Integration::InputFieldImpl::mController>;

Ui::Text::ControllerPtr ControllerFor(Ui::InputField control)
{
  return static_cast<Ui::Integration::InputFieldImpl&>(control.GetImplementation()).*GetMember(InputFieldController{});
}

struct InputEditorController
{
  using Type = Ui::Text::ControllerPtr Ui::Integration::InputEditorImpl::*;
  friend Type                          GetMember(InputEditorController);
};
template struct MemberAccess<InputEditorController, &Ui::Integration::InputEditorImpl::mController>;

Ui::Text::ControllerPtr ControllerFor(Ui::InputEditor control)
{
  return static_cast<Ui::Integration::InputEditorImpl&>(control.GetImplementation()).*GetMember(InputEditorController{});
}

template<typename Control>
void SourceAndInvalid(UiTestApplication& application)
{
  application.GetCore().SetDefaultLanguage("en_US");
  auto control    = Control::New();
  auto controller = ControllerFor(control);
  auto parent     = Actor::New();
  parent.Add(control);
  DALI_TEST_CHECK(controller->GetTextLanguage().empty());
  control.SetLanguage("sr_RS@latin");
  DALI_TEST_CHECK(controller->GetTextLanguage().empty());
  control.SetLanguage("ja_JP");
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("ja-jp"), TEST_LOCATION);
  control.SetLanguage("sr_RS@latin");
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("ja-jp"), TEST_LOCATION);
  control.SetLanguage("ko_KR");
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("ko-kr"), TEST_LOCATION);
  auto&      model    = Ui::Text::Controller::Impl::GetImplementation(*controller);
  const auto revision = model.mRenderRevision;
  control.SetLanguage("KO_kr.UTF-8");
  control.SetLanguage("ko_KR.utf8");
  DALI_TEST_EQUALS(model.mRenderRevision, revision, TEST_LOCATION);
  parent.SetLanguage("ja_JP");
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("ko-kr"), TEST_LOCATION);
  control.SetLanguage("");
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("ja-jp"), TEST_LOCATION);
  parent.SetLanguage("zh_TW.UTF-8");
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("zh-tw"), TEST_LOCATION);
  parent.SetLanguage("");
  DALI_TEST_CHECK(controller->GetTextLanguage().empty());
  control.SetLanguage("ja_JP");
  control.SetLanguage("invalid value");
  control.SetLanguage("");
  DALI_TEST_CHECK(controller->GetTextLanguage().empty());
}

template<typename Control, typename Impl>
void EventDrivenMeasurementAndScene(UiTestApplication& application)
{
  application.GetCore().SetDefaultLanguage("ja_JP");
  auto  control    = Control::New();
  auto  controller = ControllerFor(control);
  auto& impl       = static_cast<Impl&>(control.GetImplementation());
  control.SetText("Event driven text measurement");
  auto measure = [&]()
  {
    DALI_TEST_CHECK(control.GetNaturalSize().width > 0.0f);
    DALI_TEST_CHECK(impl.GetHeightForWidth(100.0f) > 0.0f);
    impl.Measure(100.0f, 100.0f);
  };

  // An ordinary effective change applies before any off-scene measurement.
  control.SetLanguage("ko_KR");
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("ko-kr"), TEST_LOCATION);
  measure();
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("ko-kr"), TEST_LOCATION);
  control.SetLanguage("");
  DALI_TEST_CHECK(controller->GetTextLanguage().empty());

  auto parent = Actor::New();
  parent.Add(control);
  parent.SetLanguage("ja_JP"); // Same effective language: no public signal.
  // Measurements now use the applied selection, including on a cache miss.
  measure();
  impl.Measure(101.0f, 101.0f);
  DALI_TEST_CHECK(controller->GetTextLanguage().empty());
  application.GetScene().Add(parent);
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("ja-jp"), TEST_LOCATION);

  // Detach does not notify language. Measuring must not repair this source change.
  parent.Remove(control);
  measure();
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("ja-jp"), TEST_LOCATION);
  auto other = Actor::New();
  other.SetLanguage("zh_CN");
  application.GetScene().Add(other);
  other.Add(control);
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("zh-cn"), TEST_LOCATION);
  parent.Add(control);
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("ja-jp"), TEST_LOCATION);
  parent.Remove(control);
  application.GetScene().Add(control);
  DALI_TEST_CHECK(controller->GetTextLanguage().empty());
  control.Unparent();

  impl.Measure(100.0f, 100.0f);
  auto& data = Ui::Internal::ViewDataImpl::Get(impl);
  DALI_TEST_CHECK(data.IsMeasureCacheValid());
  control.SetLanguage("ja_JP");
  impl.Measure(100.0f, 100.0f);
  measure();
  DALI_TEST_CHECK(controller->GetTextLanguage().empty());
  control.SetLanguage("ko_KR");
  DALI_TEST_CHECK(!data.IsMeasureCacheValid());
  measure();
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("ko-kr"), TEST_LOCATION);

  // The reverse same-effective transition also waits for an event, not a request.
  control.SetLanguage("ja_JP");
  control.SetLanguage("");
  measure();
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("ja-jp"), TEST_LOCATION);
  application.GetScene().Add(control);
  DALI_TEST_CHECK(controller->GetTextLanguage().empty());
}

template<typename Control>
void LanguageAuthoredBeforeInitialization(UiTestApplication& application)
{
  auto parent = Actor::New();
  parent.SetLanguage("ja_JP");
  for(bool inherited : {false, true})
  {
    unsigned          created = 0u;
    ConnectionTracker tracker;
    application.GetCore().GetObjectRegistry().ObjectCreatedSignal().Connect(&tracker, [&](BaseHandle object)
    {
      if(auto control = Control::DownCast(object))
      {
        ++created;
        DALI_TEST_CHECK(!ControllerFor(control));
        if(inherited)
        {
          parent.Add(control); // Off-scene hierarchy can precede UI initialization too.
        }
        else
        {
          control.SetLanguage("ja_JP");
        }
      }
    });
    auto control = Control::New();
    DALI_TEST_EQUALS(created, 1u, TEST_LOCATION);
    // Connecting a signal records its current effective value; it does not replay it.
    DALI_TEST_EQUALS(ControllerFor(control)->GetTextLanguage(), std::string("ja-jp"), TEST_LOCATION);
  }
}

template<typename Control>
void LocaleAndReentrancy(UiTestApplication& application)
{
  application.GetCore().SetDefaultLanguage("en_US");
  auto  control    = Control::New();
  auto  controller = ControllerFor(control);
  auto& model      = Ui::Text::Controller::Impl::GetImplementation(*controller);
  for(const char* initial : {"", "ja_JP"})
  {
    control.SetLanguage(initial);
    control.SetLanguage("sr_RS@latin");
    const auto revision = model.mRenderRevision;
    Adaptor::Get().LocaleChangedSignal().Emit("ko_KR");
    DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string(*initial ? "ja-jp" : ""), TEST_LOCATION);
    DALI_TEST_EQUALS(model.mRenderRevision != revision, !*initial, TEST_LOCATION);
    application.GetCore().SetDefaultLanguage("ko_KR");
  }
  // Observe both no-signal source transitions at the locale boundary.
  control.SetLanguage("");
  control.SetLanguage("ko_KR");
  DALI_TEST_CHECK(controller->GetTextLanguage().empty());
  Adaptor::Get().LocaleChangedSignal().Emit("ko_KR");
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("ko-kr"), TEST_LOCATION);
  control.SetLanguage("");
  Adaptor::Get().LocaleChangedSignal().Emit("ko_KR");
  DALI_TEST_CHECK(controller->GetTextLanguage().empty());

  auto parent = Actor::New();
  auto other  = Actor::New();
  other.SetLanguage("zh_TW");
  ConnectionTracker tracker;
  parent.LanguageChangedSignal().Connect(&tracker, [&](Actor, StringView)
  {
    other.Add(control);
  });
  parent.Add(control);
  parent.SetLanguage("ja_JP");
  DALI_TEST_EQUALS(control.GetParent(), other, TEST_LOCATION);
  DALI_TEST_EQUALS(controller->GetTextLanguage(), std::string("zh-tw"), TEST_LOCATION);
}
} // namespace

int UtcDaliActorTextLanguageLabelSourceP(void)
{
  UiTestApplication application;
  SourceAndInvalid<Ui::Label>(application);
  END_TEST;
}

int UtcDaliActorTextLanguageLabelMeasurementUsesAppliedLanguageP(void)
{
  UiTestApplication application;
  EventDrivenMeasurementAndScene<Ui::Label, Ui::Integration::LabelImpl>(application);
  END_TEST;
}

int UtcDaliActorTextLanguageLabelLocaleP(void)
{
  UiTestApplication application;
  LocaleAndReentrancy<Ui::Label>(application);
  END_TEST;
}

int UtcDaliActorTextLanguageInputFieldSourceP(void)
{
  UiTestApplication application;
  SourceAndInvalid<Ui::InputField>(application);
  END_TEST;
}

int UtcDaliActorTextLanguageInputFieldMeasurementUsesAppliedLanguageP(void)
{
  UiTestApplication application;
  EventDrivenMeasurementAndScene<Ui::InputField, Ui::Integration::InputFieldImpl>(application);
  END_TEST;
}

int UtcDaliActorTextLanguageInputFieldLocaleP(void)
{
  UiTestApplication application;
  LocaleAndReentrancy<Ui::InputField>(application);
  END_TEST;
}

int UtcDaliActorTextLanguageInputEditorSourceP(void)
{
  UiTestApplication application;
  SourceAndInvalid<Ui::InputEditor>(application);
  END_TEST;
}

int UtcDaliActorTextLanguageInputEditorMeasurementUsesAppliedLanguageP(void)
{
  UiTestApplication application;
  EventDrivenMeasurementAndScene<Ui::InputEditor, Ui::Integration::InputEditorImpl>(application);
  END_TEST;
}

int UtcDaliActorTextLanguageInputEditorLocaleP(void)
{
  UiTestApplication application;
  LocaleAndReentrancy<Ui::InputEditor>(application);
  END_TEST;
}

int UtcDaliActorTextLanguageLabelBeforeInitializationP(void)
{
  UiTestApplication application;
  LanguageAuthoredBeforeInitialization<Ui::Label>(application);
  END_TEST;
}

int UtcDaliActorTextLanguageInputFieldBeforeInitializationP(void)
{
  UiTestApplication application;
  LanguageAuthoredBeforeInitialization<Ui::InputField>(application);
  END_TEST;
}

int UtcDaliActorTextLanguageInputEditorBeforeInitializationP(void)
{
  UiTestApplication application;
  LanguageAuthoredBeforeInitialization<Ui::InputEditor>(application);
  END_TEST;
}
